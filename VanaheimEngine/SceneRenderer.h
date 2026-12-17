#pragma once
#include <vector>
#include "LightingSettings.h"

class Graphics;
class GameObject;

// Engine-owned DX11 render orchestration. Scene supplies objects and settings;
// the renderer owns the camera-independent shadow resource and pass lifecycle.
class SceneRenderer final
{
public:
    SceneRenderer() = default;
    ~SceneRenderer();
    SceneRenderer(const SceneRenderer&) = delete;
    SceneRenderer& operator=(const SceneRenderer&) = delete;

    void Prepare(Graphics& graphics, const std::vector<GameObject*>& objects,
                 const LightingSettings& lighting, bool shadows);
    void Render(const std::vector<GameObject*>& objects, const LightingSettings& lighting) const;
    HRESULT GetShadowStatus() const { return m_status; }
    unsigned int GetShadowDraws() const { return m_shadowDraws; }
private:
    HRESULT RenderShadowCasters(Graphics& graphics, const std::vector<GameObject*>& objects,
                                const DirectX::XMFLOAT4X4& projection);
    static constexpr UINT Resolution = 2048;
    HRESULT m_status = S_FALSE;
    unsigned int m_shadowDraws = 0;
    struct Cascade
    {
        ID3D11DepthStencilView* depth = nullptr;
        ID3D11ShaderResourceView* view = nullptr;
        DirectX::XMFLOAT4X4 projection{};
    };
    Cascade m_cascades[2]{};
};
