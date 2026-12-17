#include "VanaheimPCH.h"
#include "SceneRenderer.h"
#include "Graphics.h"
#include "Material_Basic.h"
#include "ModelComponent.h"
#include "RenderComponent.h"

SceneRenderer::~SceneRenderer()
{
    DELETE_RESOURCE(m_depth);
    DELETE_RESOURCE(m_view);
}

void SceneRenderer::Prepare(Graphics& graphics, const std::vector<GameObject*>& objects,
                            const LightingSettings& lighting, bool shadows)
{
    m_status = S_FALSE;
    m_shadowDraws = 0;
    if (!shadows) return;
    if (!graphics.GetDeviceContext()) { m_status = E_UNEXPECTED; return; }
    m_status = S_OK;
    if (!m_depth || !m_view)
        m_status = graphics.CreateShadowDepthResources(Resolution, &m_depth, &m_view);
    if (SUCCEEDED(m_status))
        m_status = Graphics::BuildShadowProjection(
            {lighting.shadowCenter[0], lighting.shadowCenter[1], lighting.shadowCenter[2]},
            {lighting.direction[0], lighting.direction[1], lighting.direction[2]},
            lighting.shadowRadius, m_lightMatrix);
    if (SUCCEEDED(m_status))
    {
        Graphics::ShadowPass pass(graphics.GetDeviceContext(), m_depth, Resolution);
        m_status = pass.IsActive() ? RenderShadowCasters(graphics, objects) : E_FAIL;
    }
}

HRESULT SceneRenderer::RenderShadowCasters(Graphics& graphics, const std::vector<GameObject*>& objects)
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
                values[row*4+col] = m_lightMatrix.m[row][col];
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
                hr = material->SetShadowMap(m_status == S_OK ? m_view : nullptr, m_lightMatrix, Resolution);
            LOG_HRESULT(hr, "SceneRenderer::Render", __FILE__, std::to_string(__LINE__));
        }
        object->Render();
    }
}
