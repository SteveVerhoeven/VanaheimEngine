#include "VanaheimPCH.h"
#include "Texture.h"

#include "Window.h"
#include "Graphics.h"

#include <algorithm>
#include <cctype>

Texture::Texture(const std::string& filePath)
		: Texture(filePath, false)
{}
Texture::Texture(const std::string& filePath, const bool isEditorResource, ColorSpace colorSpace)
		: m_pShaderResourceView(nullptr)
		, m_Path(filePath)
		, m_EditorResource(isEditorResource)
		, m_colorSpace(colorSpace)
{
	Initialize(filePath);
}
Texture::~Texture()
{
	DELETE_RESOURCE(m_pShaderResourceView);
}

void Texture::Initialize(const std::string& filePath)
{
	// Reference: https://cpp.hotexamples.com/examples/-/-/LoadFromWICFile/cpp-loadfromwicfile-function-examples.html
	auto* graphics = Locator::GetGraphicsService();
	if (!graphics || !graphics->GetDevice() || filePath.empty()) return;
	ID3D11Device* pDevice{ graphics->GetDevice() };

	// ********************
	// Load Image from File
	// ********************
	DirectX::TexMetadata info{};
	DirectX::ScratchImage* pImage{ new DirectX::ScratchImage() };
	LoadImageFromFile(pImage, info, filePath);
	if (!pImage->GetImages() || !pImage->GetImageCount()) { DELETE_POINTER(pImage); return; }

	// *****************************
	// Create a Shader Resource View
	// *****************************
	/* CreateShaderResourceView - parameters */
	ID3D11Device* pD3DDevice{ pDevice };
	if (m_colorSpace == ColorSpace::Linear && DirectX::IsSRGB(info.format))
	{
		if (!pImage->OverrideFormat(DirectX::MakeTypelessUNORM(info.format)))
		{
			DELETE_POINTER(pImage);
			return;
		}
		info = pImage->GetMetadata();
	}
	const DirectX::Image* srcImages{ pImage->GetImages() };
	size_t nimages{ pImage->GetImageCount() };
	const DirectX::TexMetadata& metadata{ info };
	ID3D11ShaderResourceView* newView = nullptr;
	ID3D11ShaderResourceView** ppSRV{ &newView };

	// Explanation for all parameters in link below
	// Reference: https://docs.microsoft.com/en-us/windows/win32/api/d3d11/nf-d3d11-id3d11device-createshaderresourceview
	HRESULT hr = DirectX::CreateShaderResourceViewEx(pD3DDevice, srcImages, nimages, metadata,
		D3D11_USAGE_DEFAULT, D3D11_BIND_SHADER_RESOURCE, 0, 0, m_colorSpace == ColorSpace::SRGB, ppSRV);
	if (SUCCEEDED(hr)) { DELETE_RESOURCE(m_pShaderResourceView); m_pShaderResourceView = newView; m_Path = filePath; }
	else if (newView) newView->Release();
	LOG_HRESULT(hr, "Texture::Initialize", __FILE__, std::to_string(__LINE__));

	DELETE_POINTER(pImage);
}

void Texture::onNotify(ObserverEvent event)
{
	if (event == ObserverEvent::REBUILD_LANDSCAPE)
	{
		Initialize(m_Path);
	}
}

void Texture::LoadImageFromFile(DirectX::ScratchImage* pImage, DirectX::TexMetadata& info, const std::string& filePath)
{
	// Reference: https://cpp.hotexamples.com/examples/-/-/LoadFromWICFile/cpp-loadfromwicfile-function-examples.html
	const auto dot = filePath.find_last_of('.');
	std::string extension = dot == std::string::npos ? std::string{} : filePath.substr(dot);
	std::transform(extension.begin(), extension.end(), extension.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
	std::wstring widePath = std::wstring(filePath.begin(), filePath.end());

	if (extension.find(".dds") != std::string::npos)
	{
		LOG_HRESULT(LoadFromDDSFile(widePath.c_str(), DirectX::DDS_FLAGS_NONE, &info, *pImage), "Texture::LoadImageFromFile", __FILE__, std::to_string(__LINE__));
	}
	else if (extension.find(".tga") != std::string::npos)
	{
		LOG_HRESULT(LoadFromTGAFile(widePath.c_str(), &info, *pImage), "Texture::LoadImageFromFile", __FILE__, std::to_string(__LINE__));
	}
	else
	{
		LOG_HRESULT(LoadFromWICFile(widePath.c_str(), DirectX::TEX_FILTER_DEFAULT, &info, *pImage), "Texture::LoadImageFromFile", __FILE__, std::to_string(__LINE__));
	}
}