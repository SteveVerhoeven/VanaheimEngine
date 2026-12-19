#include "VanaheimPCH.h"
#include "Material_Basic.h"

Material_Basic::Material_Basic()
			   : Material("../VanaheimEngine/Resources/Shaders/PosCol3D_MeshTest.fx", "BASIC")
{ m_SamplingState = SamplingType::ANISOTROPIC; }
Material_Basic::~Material_Basic()
{}

void Material_Basic::Initialize(ID3D11Device* pDevice)
{
    Material::Initialize(pDevice);
    if(m_IsInitialized){
        m_shadowWorld=m_pDirectXEffect->GetVariableByName("gWorld")->AsMatrix();
        m_shadowProjection=m_pDirectXEffect->GetVariableByName("gLightViewProjection")->AsMatrix();
    }
}
void Material_Basic::Update(GameObject* pParentGameObject)
{ Material::Update(pParentGameObject); }

HRESULT Material_Basic::BindShadow(const DirectX::XMFLOAT4X4& world,
                                   const DirectX::XMFLOAT4X4& projection)
{
    // ShadowVS needs neither the camera nor the inverse transpose. FX11's
    // Win32 interface accepts mutable float buffers, so pass local copies.
    if(!m_shadowWorld || !m_shadowWorld->IsValid() || !m_shadowProjection ||
       !m_shadowProjection->IsValid())return E_UNEXPECTED;
    auto model=world;
    auto light=projection;
    const HRESULT hr=m_shadowWorld->SetMatrix(&model._11);
    return FAILED(hr)?hr:m_shadowProjection->SetMatrix(&light._11);
}
