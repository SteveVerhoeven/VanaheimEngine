#pragma once
#include "Material.h"
#include "Texture.h"
#include "LightingSettings.h"

class GameObject;
class Material_Basic final : public Material
{
	public:
		Material_Basic();
		virtual ~Material_Basic();

		Material_Basic(const Material_Basic&) = delete;
		Material_Basic& operator=(const Material_Basic&) = delete;
		Material_Basic(Material_Basic&&) = delete;
		Material_Basic& operator=(Material_Basic&&) = delete;

		struct Surface
        {
            std::vector<DirectX::XMFLOAT4> scatter;
            unsigned coarseIndices=0;
            bool water=false;
            float opacity = 1.f;
            float roughness = .65f, metallic = 0, emission = 0, weathering = 0;
            std::string baseColor, metallicRoughness, normal;
        };
        bool IsInstance() const override { return true; }
        const Surface& GetSurface() const { return m_surface; }
        void Initialize(ID3D11Device* pDevice) override;
		void Update(GameObject* pParentGameObject) override;

		HRESULT BindShadow(const DirectX::XMFLOAT4X4& world,const DirectX::XMFLOAT4X4& projection);
        HRESULT SetLocalLights(const LightingSettings& scene)
        {
            if (!m_pDirectXEffect) return E_UNEXPECTED;
            float values[LightingSettings::Capacity * 12]{};
            unsigned count = 0;
            for (const auto& lamp : scene.lights)
            {
                if (!(lamp.intensity > 0 && lamp.radius > 0)) continue;
                float* dst = values + count++ * 12;
                for (int i = 0; i < 3; ++i)
                {
                    dst[i] = lamp.position[i];
                    dst[4+i] = lamp.color[i];
                    dst[8+i] = lamp.direction[i];
                }
                dst[3] = lamp.radius;
                dst[7] = lamp.intensity;
                dst[11] = lamp.coneCosine;
            }
            auto* buffer = m_pDirectXEffect->GetVariableByName("gLocalLights")->AsVector();
            auto* size = m_pDirectXEffect->GetVariableByName("gLightCount")->AsScalar();
            if (!buffer->IsValid() || !size->IsValid()) return E_FAIL;
            if (count && FAILED(buffer->SetFloatVectorArray(values, 0, count*3))) return E_FAIL;
            return size->SetInt(static_cast<int>(count));
        }

        HRESULT SetLandscape(const std::vector<DirectX::XMFLOAT4>& scatter,unsigned coarse,bool water,bool terrain)
        {
            if (!m_pDirectXEffect || scatter.size()>64) return E_INVALIDARG;
            auto* offsets=m_pDirectXEffect->GetVariableByName("gScatter")->AsVector();
            auto* enabled=m_pDirectXEffect->GetVariableByName("gScatterEnabled")->AsScalar();
            auto* ground=m_pDirectXEffect->GetVariableByName("gTerrain")->AsScalar();
            if(!ground->IsValid() || FAILED(ground->SetBool(terrain))) return E_FAIL;
            auto* wet=m_pDirectXEffect->GetVariableByName("gWater")->AsScalar();
            if (!offsets->IsValid() || !enabled->IsValid() || !wet->IsValid()) return E_FAIL;
            auto values=scatter;
            if (!values.empty() && FAILED(offsets->SetFloatVectorArray(&values.front().x,0,static_cast<UINT>(values.size())))) return E_FAIL;
            if (FAILED(enabled->SetBool(!values.empty())) || FAILED(wet->SetBool(water))) return E_FAIL;
            m_surface.scatter=scatter;
            m_surface.coarseIndices=coarse;
            m_surface.water=water;
            return S_OK;
        }
        HRESULT SetEnvironment(ID3D11ShaderResourceView* view, float strength, float skyFill)
        {
            if (!m_pDirectXEffect) return E_UNEXPECTED;
            auto* probe = m_pDirectXEffect->GetVariableByName("gEnvironment")->AsShaderResource();
            auto* level = m_pDirectXEffect->GetVariableByName("gEnvironmentStrength")->AsScalar();
            auto* fill = m_pDirectXEffect->GetVariableByName("gSkyFill")->AsScalar();
            if (!probe->IsValid() || !level->IsValid() || !fill->IsValid()) return E_FAIL;
            HRESULT hr = probe->SetResource(view);
            if (SUCCEEDED(hr)) hr = fill->SetFloat(view ? skyFill : 0.f);
            return FAILED(hr) ? hr : level->SetFloat(view ? strength : 0.f);
        }
        HRESULT SetOpacity(float value)
        {
            if (!m_pDirectXEffect || !(value >= 0 && value <= 1)) return E_INVALIDARG;
            const HRESULT hr = m_pDirectXEffect->GetVariableByName("gOpacity")->AsScalar()->SetFloat(value);
            if (SUCCEEDED(hr)) m_surface.opacity = value;
            return hr;
        }
        void SetEmission(float value)
        {
            if (m_pDirectXEffect && value >= 0 && value <= 100 &&
                SUCCEEDED(m_pDirectXEffect->GetVariableByName("gEmission")->AsScalar()->SetFloat(value))) m_surface.emission = value;
        }
        void SetWeathering(float value)
        {
            if (m_pDirectXEffect && value >= 0 && value <= 1 &&
                SUCCEEDED(m_pDirectXEffect->GetVariableByName("gWeathering")->AsScalar()->SetFloat(value))) m_surface.weathering = value;
        }

        // Load an optional texture set from explicit asset paths.
		HRESULT LoadPBRTextures(const std::string& baseColor, const std::string& metallicRoughness, const std::string& normal)
		{
			if (!m_pDirectXEffect || !m_pDirectXEffect->IsValid()) return E_UNEXPECTED;
			auto base=Texture::Acquire(baseColor,Texture::ColorSpace::SRGB);
            auto mr=Texture::Acquire(metallicRoughness,Texture::ColorSpace::Linear);
            auto normals=Texture::Acquire(normal,Texture::ColorSpace::Linear);
            if ((!baseColor.empty() && !base) || (!metallicRoughness.empty() && !mr) ||
                (!normal.empty() && !normals)) return E_FAIL;
            HRESULT hr=SetBaseColorMap(base?base->GetShaderResourceView():nullptr);
            if (SUCCEEDED(hr)) hr=SetMetallicRoughnessMap(mr?mr->GetShaderResourceView():nullptr);
            if (SUCCEEDED(hr)) hr=SetNormalMap(normals?normals->GetShaderResourceView():nullptr);
            if (FAILED(hr)) return hr;
            m_base=base; m_mr=mr; m_normals=normals;
            m_surface.baseColor = baseColor;
            m_surface.metallicRoughness = metallicRoughness;
            m_surface.normal = normal;
			return S_OK;
		}

		// Resources are retained by the Effects runtime after successful binding.
		HRESULT SetPBRTexture(const char* resourceName, const char* enabledName, ID3D11ShaderResourceView* texture)
		{
			if (!m_pDirectXEffect || !m_pDirectXEffect->IsValid()) return E_UNEXPECTED;
			auto* resource = m_pDirectXEffect->GetVariableByName(resourceName)->AsShaderResource();
			auto* enabled = m_pDirectXEffect->GetVariableByName(enabledName)->AsScalar();
			if (!resource->IsValid() || !enabled->IsValid()) return E_FAIL;
			HRESULT hr = resource->SetResource(texture);
			if (FAILED(hr)) return hr;
			return enabled->SetBool(texture != nullptr);
		}
		HRESULT SetNormalMap(ID3D11ShaderResourceView* texture)
		{ return SetPBRTexture("gNormalMap", "gUseNormalMap", texture); }
		HRESULT SetBaseColorMap(ID3D11ShaderResourceView* texture)
		{ return SetPBRTexture("gBaseColorMap", "gUseBaseColorMap", texture); }
		HRESULT SetMetallicRoughnessMap(ID3D11ShaderResourceView* texture)
		{ return SetPBRTexture("gMetallicRoughnessMap", "gUseMetallicRoughnessMap", texture); }
		// Matrix follows the same row-vector convention as the mesh shader.
		HRESULT SetShadowMap(ID3D11ShaderResourceView* texture, const DirectX::XMFLOAT4X4& lightViewProjection, UINT resolution, float bias, float softness)
		{
			if (!m_pDirectXEffect || !m_pDirectXEffect->IsValid()) return E_UNEXPECTED;
			if (texture && (!resolution || !(bias >= 0.0f))) return E_INVALIDARG;
			auto* matrix = m_pDirectXEffect->GetVariableByName("gLightViewProjection")->AsMatrix();
			auto* texel = m_pDirectXEffect->GetVariableByName("gShadowTexelSize")->AsVector();
			auto* depthBias = m_pDirectXEffect->GetVariableByName("gShadowBias")->AsScalar();
			if (!matrix->IsValid() || !texel->IsValid() || !depthBias->IsValid()) return E_FAIL;
			if (!texture) return SetPBRTexture("gShadowMap", "gUseShadowMap", nullptr);
			float m[16];
			for (UINT row = 0; row < 4; ++row)
				for (UINT col = 0; col < 4; ++col) m[row*4+col] = lightViewProjection.m[row][col];
			float size[4] = {softness/resolution, softness/resolution, 0, 0};
			HRESULT hr = matrix->SetMatrix(m);
			if (FAILED(hr)) return hr;
			hr = texel->SetFloatVector(size);
			if (FAILED(hr)) return hr;
			hr = depthBias->SetFloat(bias);
			if (FAILED(hr)) return hr;
			return SetPBRTexture("gShadowMap", "gUseShadowMap", texture);
		}
		HRESULT SetNearShadow(ID3D11ShaderResourceView* texture, DirectX::XMFLOAT4X4 projection)
        {
            if (!m_pDirectXEffect) return E_UNEXPECTED;
            auto* matrix=m_pDirectXEffect->GetVariableByName("gNearProjection")->AsMatrix();
            auto* view=m_pDirectXEffect->GetVariableByName("gNearMap")->AsShaderResource();
            if (!matrix->IsValid() || !view->IsValid()) return E_FAIL;
            const HRESULT hr=matrix->SetMatrix(&projection._11);
            return FAILED(hr) ? hr : view->SetResource(texture);
        }
        HRESULT SetAtmosphere(float exposure, float fogDensity, const DirectX::XMFLOAT3& fogColor)
		{
			if (!m_pDirectXEffect || !m_pDirectXEffect->IsValid()) return E_UNEXPECTED;
			if (!(exposure >= 0.0f && exposure <= 100.0f && fogDensity >= 0.0f)) return E_INVALIDARG;
			auto* e = m_pDirectXEffect->GetVariableByName("gExposure")->AsScalar();
			auto* f = m_pDirectXEffect->GetVariableByName("gFogDensity")->AsScalar();
			auto* c = m_pDirectXEffect->GetVariableByName("gFogColor")->AsVector();
			if (!e->IsValid() || !f->IsValid() || !c->IsValid()) return E_FAIL;
			float color[4] = {fogColor.x, fogColor.y, fogColor.z, 0.0f};
			HRESULT hr = e->SetFloat(exposure);
			if (FAILED(hr)) return hr;
			hr = f->SetFloat(fogDensity);
			return FAILED(hr) ? hr : c->SetFloatVector(color);
		}
		HRESULT SetLighting(const DirectX::XMFLOAT3& direction, const DirectX::XMFLOAT3& color, float intensity, const DirectX::XMFLOAT3& ambient)
		{
			if (!m_pDirectXEffect || !m_pDirectXEffect->IsValid()) return E_UNEXPECTED;
			if (!(direction.x*direction.x + direction.y*direction.y + direction.z*direction.z > 1e-8f) || !(intensity >= 0.0f)) return E_INVALIDARG;
			auto* d = m_pDirectXEffect->GetVariableByName("gSunDirection")->AsVector();
			auto* c = m_pDirectXEffect->GetVariableByName("gSunColor")->AsVector();
			auto* a = m_pDirectXEffect->GetVariableByName("gAmbientColor")->AsVector();
			auto* i = m_pDirectXEffect->GetVariableByName("gSunIntensity")->AsScalar();
			if (!d->IsValid() || !c->IsValid() || !a->IsValid() || !i->IsValid()) return E_FAIL;
			float dv[4] = {direction.x,direction.y,direction.z,0};
			float cv[4] = {color.x,color.y,color.z,0};
			float av[4] = {ambient.x,ambient.y,ambient.z,0};
			HRESULT hr = d->SetFloatVector(dv);
			if (FAILED(hr)) return hr;
			hr = c->SetFloatVector(cv);
			if (FAILED(hr)) return hr;
			hr = a->SetFloatVector(av);
			return FAILED(hr) ? hr : i->SetFloat(intensity);
		}
		HRESULT SetSurfaceProperties(float roughness, float metallic)
		{
			if (!m_pDirectXEffect || !m_pDirectXEffect->IsValid()) return E_UNEXPECTED;
			auto* r = m_pDirectXEffect->GetVariableByName("gRoughness")->AsScalar();
			auto* m = m_pDirectXEffect->GetVariableByName("gMetallic")->AsScalar();
			if (!r->IsValid() || !m->IsValid()) return E_FAIL;
			HRESULT hr = r->SetFloat(roughness);
			if (SUCCEEDED(hr)) hr = m->SetFloat(metallic);
            if (SUCCEEDED(hr))
            {
                m_surface.roughness = roughness;
                m_surface.metallic = metallic;
            }
            return hr;
		}

	protected:

	private:
        // Borrowed from this material's effect.
        ID3DX11EffectMatrixVariable* m_shadowWorld=nullptr;
        ID3DX11EffectMatrixVariable* m_shadowProjection=nullptr;
        Surface m_surface{};
        std::shared_ptr<Texture> m_base,m_mr,m_normals;

};