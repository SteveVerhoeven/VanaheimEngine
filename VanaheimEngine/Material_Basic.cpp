#include "VanaheimPCH.h"
#include "Material_Basic.h"

Material_Basic::Material_Basic()
			   : Material("../VanaheimEngine/Resources/Shaders/PosCol3D_MeshTest.fx", "BASIC")
{ m_SamplingState = SamplingType::ANISOTROPIC; }
Material_Basic::~Material_Basic()
{}

void Material_Basic::Initialize(ID3D11Device* pDevice)
{ Material::Initialize(pDevice); }
void Material_Basic::Update(GameObject* pParentGameObject)
{ Material::Update(pParentGameObject); }