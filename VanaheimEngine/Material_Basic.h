#pragma once
#include "Material.h"
#include "Texture.h"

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

		void Initialize(ID3D11Device* pDevice) override;
		void Update(GameObject* pParentGameObject) override;

		// Load an optional texture set from explicit asset paths.
		HRESULT LoadPBRTextures(const std::string& baseColor, const std::string& metallicRoughness, const std::string& normal)
		{
			if (!m_pDirectXEffect || !m_pDirectXEffect->IsValid()) return E_UNEXPECTED;
			if (!baseColor.empty())
			{
				Texture texture(baseColor);
				if (!texture.GetShaderResourceView()) return E_FAIL;
				HRESULT hr = SetBaseColorMap(texture.GetShaderResourceView());
				if (FAILED(hr)) return hr;
			}
			if (!metallicRoughness.empty())
			{
				Texture texture(metallicRoughness);
				if (!texture.GetShaderResourceView()) return E_FAIL;
				HRESULT hr = SetMetallicRoughnessMap(texture.GetShaderResourceView());
				if (FAILED(hr)) return hr;
			}
			if (!normal.empty())
			{
				Texture texture(normal);
				if (!texture.GetShaderResourceView()) return E_FAIL;
				HRESULT hr = SetNormalMap(texture.GetShaderResourceView());
				if (FAILED(hr)) return hr;
			}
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
		HRESULT SetSurfaceProperties(float roughness, float metallic)
		{
			if (!m_pDirectXEffect || !m_pDirectXEffect->IsValid()) return E_UNEXPECTED;
			auto* r = m_pDirectXEffect->GetVariableByName("gRoughness")->AsScalar();
			auto* m = m_pDirectXEffect->GetVariableByName("gMetallic")->AsScalar();
			if (!r->IsValid() || !m->IsValid()) return E_FAIL;
			HRESULT hr = r->SetFloat(roughness);
			return FAILED(hr) ? hr : m->SetFloat(metallic);
		}

	protected:

	private:

};