#include "VanaheimPCH.h"
#include "SceneRenderer.h"
#include "Graphics.h"
#include <cmath>
#include "Material_Basic.h"
#include "ModelComponent.h"
#include "RenderComponent.h"

SceneRenderer::~SceneRenderer()
{
    for (auto& cascade : m_cascades)
    {
        DELETE_RESOURCE(cascade.depth);
        DELETE_RESOURCE(cascade.view);
    }
}

void SceneRenderer::Prepare(Graphics& graphics, const std::vector<GameObject*>& objects,
                            const LightingSettings& lighting, bool shadows)
{
    m_status = S_FALSE;
    m_shadowDraws = 0;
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
        m_status = pass.IsActive() ? RenderShadowCasters(graphics, objects, cascade.projection) : E_FAIL;
        if (FAILED(m_status)) return;
    }
}

HRESULT SceneRenderer::RenderShadowCasters(Graphics& graphics, const std::vector<GameObject*>& objects,
                                           const DirectX::XMFLOAT4X4& projection)
{
    for (auto* object : objects)
    {
        if (!object || object->GetToBeRemoved()) continue;
        auto* model = object->GetComponent<ModelComponent>();
        auto* renderer = object->GetComponent<RenderComponent>();
        if (!model || !renderer || !model->GetMesh()) continue;
        auto* material = dynamic_cast<Material_Basic*>(model->GetMaterial());
        if (!material) continue;
        material->Update(object);
        auto* effect = material->GetEffect();
        if (!effect || !effect->IsValid()) return E_UNEXPECTED;
        auto* matrix = effect->GetVariableByName("gLightViewProjection")->AsMatrix();
        if (!matrix->IsValid()) return E_FAIL;
        float values[16];
        for (UINT row = 0; row < 4; ++row)
            for (UINT col = 0; col < 4; ++col)
                values[row*4+col] = projection.m[row][col];
        HRESULT hr = matrix->SetMatrix(values);
        if (FAILED(hr)) return hr;
        hr = renderer->RenderShadowMesh(graphics.GetDeviceContext(), model->GetMesh(), material);
        if (FAILED(hr)) return hr;
        if (hr == S_OK) ++m_shadowDraws;
    }
    return S_OK;
}

void SceneRenderer::Render(const std::vector<GameObject*>& objects, const LightingSettings& l) const
{
    for (auto* object : objects)
    {
        if (!object || object->GetToBeRemoved()) continue;
        auto* model = object->GetComponent<ModelComponent>();
        auto* material = model ? dynamic_cast<Material_Basic*>(model->GetMaterial()) : nullptr;
        if (material)
        {
            HRESULT hr = material->SetLighting({l.direction[0], l.direction[1], l.direction[2]},
                {l.color[0], l.color[1], l.color[2]}, l.intensity,
                {l.ambient[0], l.ambient[1], l.ambient[2]});
            if (SUCCEEDED(hr))
                hr = material->SetLocalLights(l);
            if (SUCCEEDED(hr))
                hr = material->SetAtmosphere(1.0f, l.fogDensity, {l.fogColor[0], l.fogColor[1], l.fogColor[2]});
            if (SUCCEEDED(hr))
                hr = material->SetShadowMap(m_status == S_OK ? m_cascades[0].view : nullptr, m_cascades[0].projection, Resolution);
            if (SUCCEEDED(hr))
                hr = material->SetNearShadow(m_status == S_OK ? m_cascades[1].view : nullptr, m_cascades[1].projection);
            LOG_HRESULT(hr, "SceneRenderer::Render", __FILE__, std::to_string(__LINE__));
        }
        object->Render();
    }
}
