#include "VanaheimPCH.h"
#include "Texture.h"
#include "AssetLinks.h"

#include "Window.h"
#include "Graphics.h"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <map>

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
		D3D11_USAGE_DEFAULT, D3D11_BIND_SHADER_RESOURCE, 0, 0,
#ifdef _WIN64
		m_colorSpace == ColorSpace::SRGB ? DirectX::CREATETEX_FORCE_SRGB : DirectX::CREATETEX_DEFAULT,
#else
		m_colorSpace == ColorSpace::SRGB,
#endif
		ppSRV);
	if (SUCCEEDED(hr)) { DELETE_RESOURCE(m_pShaderResourceView); m_pShaderResourceView = newView; m_Path = filePath; }
	else if (newView) newView->Release();
	LOG_HRESULT(hr, "Texture::Initialize", __FILE__, std::to_string(__LINE__));

	DELETE_POINTER(pImage);
}

// Only called from the graphics thread. Weak entries cannot outlive scene ownership.
std::shared_ptr<Texture> Texture::Acquire(const std::string& requested,ColorSpace space)
{
    const auto path=AssetLinks::Resolve(requested);
    if(path.empty()) return {};
    namespace fs=std::filesystem;
    struct Entry { fs::file_time_type stamp{}; std::weak_ptr<Texture> image; };
    static std::map<std::pair<std::string,ColorSpace>,Entry> cache;
    std::error_code ec;
    auto file=fs::canonical(path,ec);
    if(ec) return {};
    auto stamp=fs::last_write_time(file,ec);
    if(ec) return {};
    if(cache.size()>256)
    {
        for(auto it=cache.begin();it!=cache.end();)
        {
            if(it->second.image.expired()) it=cache.erase(it);
            else ++it;
        }
    }
    auto& entry=cache[std::make_pair(file.generic_string(),space)];
    if(entry.stamp==stamp)
    {
        if(auto image=entry.image.lock()) return image;
    }
    auto texture=std::make_shared<Texture>(path,false,space);
    if(!texture->GetShaderResourceView()) return {};
    entry={stamp,texture};
    return texture;
}

// Authored images remain untouched. Publish a complete mip chain only after
// compression succeeds, and never replace an existing user file.
HRESULT Texture::BakeDDS(const std::wstring& input,const std::wstring& output)
{
    using namespace DirectX;
    ScratchImage source,mips,packed;
    TexMetadata metadata{};
    HRESULT hr=LoadFromWICFile(input.c_str(),WIC_FLAGS_NONE,&metadata,source);
    if(FAILED(hr)) return hr;
    if(metadata.width%4 || metadata.height%4 || metadata.width>4096 || metadata.height>4096) return E_INVALIDARG;
    hr=GenerateMipMaps(*source.GetImage(0,0,0),TEX_FILTER_DEFAULT,0,mips);
    if(FAILED(hr)) return hr;
    hr=Compress(mips.GetImages(),mips.GetImageCount(),mips.GetMetadata(),
                DXGI_FORMAT_BC3_UNORM,TEX_COMPRESS_DEFAULT,.5f,packed);
    if(FAILED(hr)) return hr;
    const auto temp=output+L".tmp-"+std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(GetTickCount64());
    hr=SaveToDDSFile(packed.GetImages(),packed.GetImageCount(),packed.GetMetadata(),DDS_FLAGS_NONE,temp.c_str());
    if(SUCCEEDED(hr) && !MoveFileW(temp.c_str(),output.c_str())) hr=HRESULT_FROM_WIN32(GetLastError());
    if(FAILED(hr)) DeleteFileW(temp.c_str());
    return hr;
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
		LOG_HRESULT(LoadFromWICFile(widePath.c_str(), DirectX::WIC_FLAGS_NONE, &info, *pImage), "Texture::LoadImageFromFile", __FILE__, std::to_string(__LINE__));
	}
}