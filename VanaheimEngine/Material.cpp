#include "VanaheimPCH.h"
#include "Material.h"
#include "AssetPack.h"
#include <cmath>
#include <iterator>
#include <unordered_map>
#include <wrl/client.h>

#include "GameObject.h"

Material::Material(const std::string& assetPath, const std::string& name)
		 : m_IsInitialized(false)
		 , m_AssetPath(assetPath)
		 , m_Name(name)
		 , m_pDirectXEffect{ nullptr }
		 , m_pMat_WorldViewProjVariable{ nullptr }
		 , m_pDefaultTechnique{ nullptr }
		 , m_pSamplerVariable{ nullptr }
		 , m_pSamplerState_Point{ nullptr }
		 , m_pSamplerState_Linear{ nullptr }
		 , m_pSamplerState_Anisotropic{ nullptr }
		 , m_SamplingState{ SamplingType::POINT }
{}
Material::~Material()
{
	// Effect variables and techniques are borrowed from the owning effect.
	m_pMat_WorldViewProjVariable = nullptr;
	DELETE_RESOURCE(m_pSamplerState_Point);
	DELETE_RESOURCE(m_pSamplerState_Linear);
	DELETE_RESOURCE(m_pSamplerState_Anisotropic);
	m_pSamplerVariable = nullptr;
	m_pDefaultTechnique = nullptr;
	DELETE_RESOURCE(m_pDirectXEffect);
}

void Material::Initialize(ID3D11Device* pDevice)
{
	if (m_IsInitialized || !pDevice)
		return;

	// ********************************
	// Load effect
	// ********************************
	m_pDirectXEffect = LoadEffect(pDevice, m_AssetPath);
	if (!m_pDirectXEffect || !m_pDirectXEffect->IsValid())
	{
		LOG(ErrorLevel::LOG_FATAL, "Effect not loaded!");
		return;
	}

	// ********************************
	// Bind sampler state
	// ********************************
	m_pSamplerVariable = m_pDirectXEffect->GetVariableByName("gSamplerState")->AsSampler();
	// Sampler binding is optional for untextured effects.

	// ********************************
	// Bind matrix variables
	// ********************************
	m_pMat_WorldViewProjVariable = BindMatrixVariable("gWorldViewProj");
	m_WorldBinding = m_pDirectXEffect->GetVariableByName("gWorld")->AsMatrix();
	m_NormalBinding = m_pDirectXEffect->GetVariableByName("gWorldInverseTranspose")->AsMatrix();
	m_CameraBinding = m_pDirectXEffect->GetVariableByName("gCameraPosition")->AsVector();

	// ********************************
	// Create Sampler States
	// ********************************
	CreateSamplerStates(pDevice, D3D11_FILTER_MIN_MAG_MIP_POINT);
	CreateSamplerStates(pDevice, D3D11_FILTER_MIN_MAG_MIP_LINEAR);
	CreateSamplerStates(pDevice, D3D11_FILTER_ANISOTROPIC);

	m_pDefaultTechnique = BindTechniqueVariable("DefaultTechnique");

	m_IsInitialized = true;
}
void Material::Update(GameObject* pParentGameObject)
{
	using namespace DirectX;
	if (!m_IsInitialized || !pParentGameObject || !m_pDirectXEffect) return;

	CameraComponent* pCameraComponent{ Locator::GetSceneCameraService() };
	TransformComponent* pTransformComponent{ pParentGameObject->GetComponent<TransformComponent>() };

	if (!pCameraComponent || !pTransformComponent) return;

	DirectX::XMFLOAT4X4 world{ pTransformComponent->GetWorld() };
	DirectX::XMFLOAT4X4 viewProjection{ pCameraComponent->GetViewProjection() };

	DirectX::XMMATRIX matrix_world{ DirectX::XMLoadFloat4x4(&world) };
	DirectX::XMMATRIX matrix_viewProjection{ DirectX::XMLoadFloat4x4(&viewProjection) };

	DirectX::XMMATRIX wvp{ matrix_world * matrix_viewProjection };

	auto* worldVariable = m_WorldBinding;
	if (worldVariable && worldVariable->IsValid())
		worldVariable->SetMatrix((float*)&matrix_world);
	auto* cameraVariable = m_CameraBinding;
	if (cameraVariable && cameraVariable->IsValid())
	{
		DirectX::XMMATRIX inverseView = DirectX::XMLoadFloat4x4(&pCameraComponent->GetViewInverse());
		DirectX::XMFLOAT4 cameraPosition{};
		DirectX::XMStoreFloat4(&cameraPosition, inverseView.r[3]);
		cameraVariable->SetFloatVector(&cameraPosition.x);
	}
	// Optional world-space normal transform for lit effects.
	auto* normalMatrix = m_NormalBinding;
	if (normalMatrix && normalMatrix->IsValid())
	{
		DirectX::XMVECTOR determinant = DirectX::XMMatrixDeterminant(matrix_world);
		if (std::abs(DirectX::XMVectorGetX(determinant)) > 1e-8f)
		{
			DirectX::XMMATRIX inverseTranspose = DirectX::XMMatrixTranspose(DirectX::XMMatrixInverse(nullptr, matrix_world));
			normalMatrix->SetMatrix((float*)&inverseTranspose);
		}
		else
		{
			DirectX::XMMATRIX identity = DirectX::XMMatrixIdentity();
			normalMatrix->SetMatrix((float*)&identity);
		}
	}
	HRESULT hr{ m_pMat_WorldViewProjVariable->SetMatrix((float*)&wvp) };
	if (FAILED(hr))
		LOG_HRESULT(hr, "Material::Update", __FILE__, std::to_string(__LINE__));
}

// Keep only compiled bytes across scene loads. Effects own mutable material
// bindings, so each instance still gets its own effect on the current device.
ID3DX11Effect* Material::LoadEffect(ID3D11Device* pDevice, const std::string& effectFilePath)
{
    using Microsoft::WRL::ComPtr;
    struct CompiledEffect
    {
        std::string source;
        ComPtr<ID3DBlob> bytes;
    };
    static thread_local std::unordered_map<std::string,CompiledEffect> cache;
    if(!pDevice)return nullptr;
    std::string loose;
    if(!AssetPack::mounted){
        std::ifstream file(effectFilePath,std::ios::binary);
        if(!file)return nullptr;
        loose.assign(std::istreambuf_iterator<char>(file),std::istreambuf_iterator<char>());
        if(file.bad() || loose.empty())return nullptr;
    }
    const auto& source=AssetPack::mounted?AssetPack::mounted->Require(effectFilePath):loose;
    auto& compiled=cache[effectFilePath];
    // All current .fx sources are self-contained. Compare their contents so a
    // file edit is visible on the next material load, even at the same timestamp.
    if(!compiled.bytes || compiled.source!=source)
    {
        UINT flags=0;
#if defined(DEBUG) || defined(_DEBUG)
        flags=D3DCOMPILE_DEBUG | D3DCOMPILE_SKIP_OPTIMIZATION;
#endif
        ComPtr<ID3DBlob> bytes,errors;
        const HRESULT hr=D3DCompile(source.data(),source.size(),effectFilePath.c_str(),nullptr,nullptr,
            nullptr,"fx_5_0",flags,0,bytes.GetAddressOf(),errors.GetAddressOf());
        if(FAILED(hr)){
            if(errors)OutputDebugStringA(static_cast<const char*>(errors->GetBufferPointer()));
            LOG_HRESULT(hr,"Material::CompileEffect",__FILE__,std::to_string(__LINE__));
            return nullptr;
        }
        compiled.source=source;
        compiled.bytes=std::move(bytes);
    }
    ComPtr<ID3DX11Effect> effect;
    const HRESULT hr=D3DX11CreateEffectFromMemory(compiled.bytes->GetBufferPointer(),
        compiled.bytes->GetBufferSize(),0,pDevice,effect.GetAddressOf());
    if(FAILED(hr)){
        LOG_HRESULT(hr,"Material::LoadEffect",__FILE__,std::to_string(__LINE__));
        return nullptr;
    }
    return effect.Detach();
}

ID3DX11EffectTechnique* Material::BindTechniqueVariable(const std::string& techniqueName)
{
	// ********************************
	// Bind techniques
	// ********************************
	ID3DX11EffectTechnique* pTechnique = m_pDirectXEffect->GetTechniqueByName(techniqueName.c_str());

	if (!pTechnique->IsValid())
	{
		std::string message{};
		message += "Technique not found!\n";
		message += "Name: " + techniqueName + '\n';
		message += "Line: 129";

		LOG(ErrorLevel::LOG_FATAL, message);
	}


	return pTechnique;
}
ID3DX11EffectMatrixVariable* Material::BindMatrixVariable(const std::string& matrixName)
{
	// ********************************
	// Bind matrix
	// ********************************
	ID3DX11EffectMatrixVariable* pMatrix = m_pDirectXEffect->GetVariableByName(matrixName.c_str())->AsMatrix();

	if (!pMatrix->IsValid())
	{
		std::string message{};
		message += "Matrix not found!\n";
		message += "Name: " + matrixName + '\n';
		message += "Line: 152";

		LOG(ErrorLevel::LOG_FATAL, message);
	}

	return pMatrix;
}
ID3DX11EffectShaderResourceVariable* Material::BindTextureVariable(const std::string& textureName)
{
	// ********************************
	// Bind texture
	// ********************************
	ID3DX11EffectShaderResourceVariable* pTexture = m_pDirectXEffect->GetVariableByName(textureName.c_str())->AsShaderResource();

	if (!pTexture->IsValid())
	{
		std::string message{};
		message += "Texture not found!\n";
		message += "Name: " + textureName + '\n';
		message += "Line: 175";

		LOG(ErrorLevel::LOG_FATAL, message);
	}

	return pTexture;
}
ID3DX11EffectRasterizerVariable* Material::BindRasterizerStateVariable(const std::string& rasterizerName)
{
	// ********************************
	// Bind rasterizer state
	// ********************************
	ID3DX11EffectRasterizerVariable* pRasterizerState = m_pDirectXEffect->GetVariableByName(rasterizerName.c_str())->AsRasterizer();

	if (!pRasterizerState->IsValid())
	{
		std::string message{};
		message += "Rasterizer state not found!\n";
		message += "Name: " + rasterizerName + '\n';
		message += "Line: 197";

		LOG(ErrorLevel::LOG_FATAL, message);
	}

	return pRasterizerState;
}

void Material::CreateSamplerStates(ID3D11Device* pDevice, const D3D11_FILTER& filter)
{
	D3D11_SAMPLER_DESC samplerDescPoint{};
	samplerDescPoint.Filter = filter;
	samplerDescPoint.AddressU = D3D11_TEXTURE_ADDRESS_BORDER;
	samplerDescPoint.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
	samplerDescPoint.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
	samplerDescPoint.MipLODBias = 0;
	samplerDescPoint.MaxAnisotropy = (filter == D3D11_FILTER_ANISOTROPIC) ? 16u : 1u;
	samplerDescPoint.ComparisonFunc = D3D11_COMPARISON_NEVER;
	samplerDescPoint.MinLOD = 0.0f;
	samplerDescPoint.MaxLOD = D3D11_FLOAT32_MAX;

	const D3D11_SAMPLER_DESC* pSamplerStateDesc{ &samplerDescPoint };
	ID3D11SamplerState** ppSamplerState{};

	if (filter == D3D11_FILTER::D3D11_FILTER_MIN_MAG_MIP_POINT)
		ppSamplerState = &m_pSamplerState_Point;
	else if (filter == D3D11_FILTER::D3D11_FILTER_MIN_MAG_MIP_LINEAR)
		ppSamplerState = &m_pSamplerState_Linear;
	else if (filter == D3D11_FILTER::D3D11_FILTER_ANISOTROPIC)
		ppSamplerState = &m_pSamplerState_Anisotropic;

	// Explanation for all parameters in link below
	// Reference: https://docs.microsoft.com/en-us/windows/win32/api/d3d11/nf-d3d11-id3d11device-createsamplerstate
	HRESULT hr{ pDevice->CreateSamplerState(pSamplerStateDesc, ppSamplerState) };
	LOG_HRESULT(hr, "Material::CreateSamplerStates", std::string(__FILE__), std::to_string(__LINE__));
}