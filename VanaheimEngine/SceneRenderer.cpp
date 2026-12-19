#include "VanaheimPCH.h"
#include "SceneRenderer.h"
#include "ShadowVisibility.h"
#include "Graphics.h"
#include <cmath>
#include "Mesh.h"
#include <algorithm>
#include "Material_Basic.h"
#include "ModelComponent.h"
#include "RenderComponent.h"

SceneRenderer::~SceneRenderer()
{
    DELETE_RESOURCE(m_environment);
    for (auto& cascade : m_cascades)
    {
        DELETE_RESOURCE(cascade.depth);
        DELETE_RESOURCE(cascade.view);
    }
}

// Bake a small linear HDR sky probe. Integrate GGX lobes over directions
// instead of filtering each face in isolation, keeping edges continuous.
HRESULT SceneRenderer::UpdateEnvironment(ID3D11Device* device, const LightingSettings& sky)
{
    using namespace DirectX;
    if (!device) return E_POINTER;
    const float key[] = {sky.skyZenith[0],sky.skyZenith[1],sky.skyZenith[2],
                         sky.fogColor[0],sky.fogColor[1],sky.fogColor[2],sky.clouds};
    if (m_environment && std::equal(key,key+7,m_skyKey)) return S_OK;
    constexpr UINT edge = 32, levels = 6;
    D3D11_SUBRESOURCE_DATA data[6*levels]{};
    std::vector<XMFLOAT4> pixels[6*levels];
    const auto horizon = XMVectorSet(key[3],key[4],key[5],1);
    const auto zenith = XMVectorSet(key[0],key[1],key[2],1);
    const auto up = XMVectorSet(0,1,0,0);
    for (UINT mip=0; mip<levels; ++mip)
    {
        const UINT size = edge >> mip;
        const float rough = float(mip)/(levels-1);
        const float alpha = rough*rough;
        const UINT samples = mip ? 64 : 1;
        XMFLOAT3 kernel[64];
        for (UINT i=0; i<samples; ++i)
        {
            const float u = (i+.5f)/samples;
            const float z = 2*(1-u)/(1-u+alpha*alpha*u)-1;
            const float radius = std::sqrt((std::max)(0.f,1-z*z));
            kernel[i] = {radius*std::cos(i*2.399963f),radius*std::sin(i*2.399963f),z};
        }
        for (UINT face=0; face<6; ++face)
        {
            const UINT index = face*levels+mip;
            auto& dst = pixels[index];
            dst.resize(size*size);
            data[index].pSysMem = dst.data();
            data[index].SysMemPitch = size * static_cast<UINT>(sizeof(XMFLOAT4));
            for (UINT y=0; y<size; ++y)
            for (UINT x=0; x<size; ++x)
            {
                const float a = (2*x+1.f)/size-1, b = (2*y+1.f)/size-1;
                const XMFLOAT3 faces[] = {{1,-b,-a},{-1,-b,a},{a,1,b},{a,-1,-b},{a,-b,1},{-a,-b,-1}};
                const auto n = XMVector3Normalize(XMLoadFloat3(&faces[face]));
                const auto tangent = XMVector3Normalize(XMVector3Cross(
                    std::abs(XMVectorGetY(n))>.99f ? XMVectorSet(1,0,0,0) : up,n));
                const auto bitangent = XMVector3Cross(n,tangent);
                auto sum = XMVectorZero();
                float weight = 0;
                for (UINT i=0; i<samples; ++i)
                {
                    const auto k = kernel[i];
                    if (k.z<=0) continue;
                    const auto ray = tangent*k.x + bitangent*k.y + n*k.z;
                    const float h = XMVectorGetY(ray);
                    const float t = (std::min)(1.f,std::abs(h)*1.92f);
                    const auto pole = h<0 ? horizon*.14f : XMVectorLerp(zenith,horizon,sky.clouds*.36f);
                    sum += XMVectorLerp(horizon,pole,t*t*(3-2*t))*k.z;
                    weight += k.z;
                }
                XMStoreFloat4(&dst[y*size+x],XMVectorScale(sum,1.f/weight));
            }
        }
    }
    D3D11_TEXTURE2D_DESC desc{};
    desc.Width = desc.Height = edge;
    desc.ArraySize = 6;
    desc.MipLevels = levels;
    desc.Format = DXGI_FORMAT_R32G32B32A32_FLOAT;
    desc.SampleDesc.Count = 1;
    desc.Usage = D3D11_USAGE_IMMUTABLE;
    desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    desc.MiscFlags = D3D11_RESOURCE_MISC_TEXTURECUBE;
    ID3D11Texture2D* texture = nullptr;
    HRESULT hr = device->CreateTexture2D(&desc,data,&texture);
    if (FAILED(hr)) return hr;
    ID3D11ShaderResourceView* view = nullptr;
    D3D11_SHADER_RESOURCE_VIEW_DESC srv{};
    srv.Format = desc.Format;
    srv.ViewDimension = D3D11_SRV_DIMENSION_TEXTURECUBE;
    srv.TextureCube.MipLevels = levels;
    hr = device->CreateShaderResourceView(texture,&srv,&view);
    texture->Release();
    if (FAILED(hr)) return hr;
    DELETE_RESOURCE(m_environment);
    m_environment = view;
    std::copy(key,key+7,m_skyKey);
    return S_OK;
}

void SceneRenderer::Prepare(Graphics& graphics, const std::vector<GameObject*>& objects,
                            const LightingSettings& lighting, bool shadows)
{
    m_environmentStatus = (lighting.environment > 0 || lighting.skyFill > 0) ? UpdateEnvironment(graphics.GetDevice(), lighting) : S_FALSE;
    m_status = S_FALSE;
    m_shadowDraws = 0;
    m_shadowCulled = 0;
    m_casters.clear();
    for (auto* object : objects)
    {
        if (!object || object->GetToBeRemoved() || object->Hidden()) continue;
        auto* model=object->GetComponent<ModelComponent>();
        auto* mesh=model?model->GetMesh():nullptr;
        if(mesh && mesh->Skin() && !mesh->UploadPose(graphics.GetDeviceContext()))
        {
            m_status=E_FAIL;
            LOG_HRESULT(m_status, "SceneRenderer::UploadPose", __FILE__, std::to_string(__LINE__));
            return;
        }
        // Collect once for both cascades, preserving scene order. Keep the
        // full depth pass for animated meshes and multi-placement surfaces.
        if(!shadows || !mesh || mesh->GetAmountInstances()>0)continue;
        auto* renderer=object->GetComponent<RenderComponent>();
        auto* material=dynamic_cast<Material_Basic*>(model->GetMaterial());
        auto* transform=object->GetComponent<TransformComponent>();
        if(!renderer || !renderer->GetCanRenderComponent() || !material || !transform)continue;
        const auto& world=transform->GetWorld();
        const bool bounded=!m_referenceShadows && !mesh->Skin() && material->GetSurface().scatter.empty();
        DirectX::BoundingBox bounds{};
        if(bounded)mesh->Bounds().Transform(bounds,DirectX::XMLoadFloat4x4(&world));
        m_casters.push_back({object,mesh,renderer,material,world,bounds,bounded});
    }
    if (!shadows) return;
    if (!graphics.GetDeviceContext()) { m_status = E_UNEXPECTED; return; }
    auto* camera = Locator::GetSceneCameraService();
    if (!camera) { m_status = E_UNEXPECTED; return; }
    const auto& view = camera->GetViewInverse();
    for (int i=0;i<2;++i)
    {
        auto& cascade = m_cascades[i];
        m_status = S_OK;
        if (!cascade.depth || !cascade.view)
            m_status = graphics.CreateShadowDepthResources(Resolution, &cascade.depth, &cascade.view);
        if (FAILED(m_status)) return;
        // A wide, fixed region and a finer camera-relative region. Reuse both for the secondary view.
        const float radius = lighting.shadowRadius*(i==0 ? 1.f : .32f);
        DirectX::XMFLOAT3 center{lighting.shadowCenter[0], lighting.shadowCenter[1], lighting.shadowCenter[2]};
        if (i==1)
        {
            float advance = radius*.67f;
            center = {view._41+view._31*advance,view._42+view._32*advance,view._43+view._33*advance};
        }
        m_status = Graphics::BuildShadowProjection(center,
            {lighting.direction[0], lighting.direction[1], lighting.direction[2]},radius,cascade.projection);
        if (FAILED(m_status)) return;
        // Quantize the origin in light space to reduce crawling as the camera moves.
        const float halfSize = .5f*Resolution;
        cascade.projection._41 = std::round(cascade.projection._41*halfSize)/halfSize;
        cascade.projection._42 = std::round(cascade.projection._42*halfSize)/halfSize;
        Graphics::ShadowPass pass(graphics.GetDeviceContext(), cascade.depth, Resolution);
        m_status = pass.IsActive() ? RenderShadowCasters(graphics, cascade.projection) : E_FAIL;
        if (FAILED(m_status)) return;
    }
}

HRESULT SceneRenderer::RenderShadowCasters(Graphics& graphics,
                                           const DirectX::XMFLOAT4X4& projection)
{
    for(const auto& caster:m_casters){
        if(caster.bounded && ShadowVisibility::Outside(caster.bounds,projection,Resolution)){
            ++m_shadowCulled;
            continue;
        }
        HRESULT hr;
        if(m_referenceShadows){
            // Reproduce the original full material update for the WARP comparison.
            caster.material->Update(caster.object);
            auto* effect=caster.material->GetEffect();
            if(!effect || !effect->IsValid())return E_UNEXPECTED;
            auto* matrix=effect->GetVariableByName("gLightViewProjection")->AsMatrix();
            if(!matrix->IsValid())return E_FAIL;
            auto light=projection;
            hr=matrix->SetMatrix(&light._11);
        }else{
            hr=caster.material->BindShadow(caster.world,projection);
        }
        if(FAILED(hr))return hr;
        hr=caster.renderer->RenderShadowMesh(graphics.GetDeviceContext(),caster.mesh,caster.material);
        if(FAILED(hr))return hr;
        if(hr==S_OK)++m_shadowDraws;
    }
    return S_OK;
}

void SceneRenderer::Render(const std::vector<GameObject*>& objects, const LightingSettings& l) const
{
    using namespace DirectX;
    auto* camera=Locator::GetSceneCameraService();
    BoundingFrustum frustum;
    auto* device=Locator::GetGraphicsService();
    auto* wire=device->WireState();
    ID3D11RasterizerState* previous=nullptr;
    if(wire){
        device->GetDeviceContext()->RSGetState(&previous);
        device->GetDeviceContext()->RSSetState(wire);
    }
    const bool cull=camera && camera->OrthoHeight()==0.f;
    if(cull)
    {
        BoundingFrustum local;
        BoundingFrustum::CreateFromMatrix(local,XMLoadFloat4x4(&camera->GetProjection()));
        local.Transform(frustum,XMLoadFloat4x4(&camera->GetViewInverse()));
    }
    m_culled=0;
    for (auto* object : objects)
    {
        if (!object || object->GetToBeRemoved() || object->Hidden()) continue;
        auto* model = object->GetComponent<ModelComponent>();
        auto* material = model ? dynamic_cast<Material_Basic*>(model->GetMaterial()) : nullptr;
        if (material)
        {
            auto* mesh=model->GetMesh();
            auto* t=object->GetComponent<TransformComponent>();
            if(cull && mesh && t && mesh->GetAmountInstances()==0)
            {
                const auto& bounds=mesh->Bounds();
                BoundingBox group=bounds, world;
                bool first=true;
                for(const auto& offset:material->GetSurface().scatter)
                {
                    BoundingBox item;
                    bounds.Transform(item,XMMatrixScaling(offset.w,offset.w,offset.w)*
                        XMMatrixTranslation(offset.x,offset.y,offset.z));
                    if(first) group=item;
                    else BoundingBox::CreateMerged(group,group,item);
                    first=false;
                }
                group.Transform(world,XMLoadFloat4x4(&t->GetWorld()));
                if(!frustum.Intersects(world)) { ++m_culled; continue; }
            }
            if(material->GetSurface().water && material->GetEffect())
            {
                static const bool smoke=GetEnvironmentVariableA("VANAHEIM_SMOKE",nullptr,0)!=0;
                float seconds=smoke?0.f:static_cast<float>(GetTickCount64()%3600000ULL)*.001f;
                auto* scenes=Locator::GetSceneManagerService();
                if(scenes->Playing())seconds=scenes->PlayTime();
                material->GetEffect()->GetVariableByName("gWaveTime")->AsScalar()->SetFloat(seconds);
            }
            auto* graphics=Locator::GetGraphicsService();
            auto* effect=material->GetEffect();
            if(!effect) continue;
            const auto id=graphics->RegisterVisible(object);
            effect->GetVariableByName("gOrthoRange")->AsScalar()->SetFloat(id && camera && camera->OrthoHeight()>0?camera->GetFar():0.f);
            effect->GetVariableByName("gViewMode")->AsScalar()->SetInt(id && !graphics->gameView?graphics->editorView:0);
            effect->GetVariableByName("gObjectId")->AsScalar()->SetInt(static_cast<int>(id));
            HRESULT hr = material->SetLighting({l.direction[0], l.direction[1], l.direction[2]},
                {l.color[0], l.color[1], l.color[2]}, l.intensity,
                {l.ambient[0], l.ambient[1], l.ambient[2]});
            if (SUCCEEDED(hr))
                hr = material->SetLocalLights(l);
            if (SUCCEEDED(hr))
                hr = material->SetEnvironment(m_environmentStatus == S_OK ? m_environment : nullptr, l.environment, l.skyFill);
            if (SUCCEEDED(hr))
                hr = material->SetAtmosphere(1.0f, l.fogDensity, {l.fogColor[0], l.fogColor[1], l.fogColor[2]});
            if (SUCCEEDED(hr))
                hr = material->SetShadowMap(m_status == S_OK ? m_cascades[0].view : nullptr, m_cascades[0].projection,
                    Resolution, l.shadowBias, l.shadowSoftness);
            if (SUCCEEDED(hr))
                hr = material->SetNearShadow(m_status == S_OK ? m_cascades[1].view : nullptr, m_cascades[1].projection);
            LOG_HRESULT(hr, "SceneRenderer::Render", __FILE__, std::to_string(__LINE__));
        }
        object->Render();
    }
    if(wire){
        device->GetDeviceContext()->RSSetState(previous);
        if(previous)previous->Release();
    }
}
