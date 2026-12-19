#pragma once
#include <vector>
#include <DirectXCollision.h>
#include "LightingSettings.h"

class Graphics;
class GameObject;
class Mesh;
class RenderComponent;
class Material_Basic;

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
    HRESULT GetEnvironmentStatus() const { return m_environmentStatus; }
    HRESULT GetShadowStatus() const { return m_status; }
    unsigned int Culled() const { return m_culled; }
    unsigned int GetShadowDraws() const { return m_shadowDraws; }
    unsigned ShadowCulled() const { return m_shadowCulled; }
    void UseReferenceShadows(bool enabled) { m_referenceShadows=enabled; }
private:
    struct Caster {
        GameObject* object;
        Mesh* mesh;
        RenderComponent* renderer;
        Material_Basic* material;
        DirectX::XMFLOAT4X4 world;
        DirectX::BoundingBox bounds;
        bool bounded;
    };
    // Rebuilt during Prepare. Never reuse object pointers across frames.
    std::vector<Caster> m_casters;
    unsigned m_shadowCulled=0;
    bool m_referenceShadows=false;
    HRESULT RenderShadowCasters(Graphics& graphics,
                                const DirectX::XMFLOAT4X4& projection);
    HRESULT UpdateEnvironment(ID3D11Device* device, const LightingSettings& lighting);
    ID3D11ShaderResourceView* m_environment = nullptr;
    HRESULT m_environmentStatus = S_FALSE;
    float m_skyKey[7]{};
    static constexpr UINT Resolution = 2048;
    HRESULT m_status = S_FALSE;
    mutable unsigned int m_culled=0;
    unsigned int m_shadowDraws = 0;
    struct Cascade
    {
        ID3D11DepthStencilView* depth = nullptr;
        ID3D11ShaderResourceView* view = nullptr;
        DirectX::XMFLOAT4X4 projection{};
    };
    Cascade m_cascades[2]{};
};
