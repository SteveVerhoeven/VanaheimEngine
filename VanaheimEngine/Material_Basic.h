#pragma once
#include "Material.h"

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