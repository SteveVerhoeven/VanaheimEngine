#include "VanaheimPCH.h"
#include "Graphics.h"
#include "CameraComponent.h"
#include "Window.h"
#include "Application.h"
#include "Material.h"
#include "ScreenshotImage.h"
#include "CinematicAvi.h"
#include <chrono>
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <wrl/client.h>

#include "backends\imgui_impl_dx11.h"
#include "backends\imgui_impl_win32.h"

Graphics::Graphics(HWND hWnd, const int width, const int height)
		 : m_Window(hWnd)
		 , m_pDevice(nullptr)
		 , m_pDeviceContext(nullptr)
		 , m_pDXGIFactory(nullptr)
		 , m_pSwapChain(nullptr)
		 , m_pDepthStencilBufferGame(nullptr)
		 , m_pDepthStencilBufferCamera(nullptr)
		 , m_pDepthStencilViewGame(nullptr)
		 , m_pDepthStencilViewCamera(nullptr)
		 , m_pRenderTargetBuffer_Main(nullptr)
		 , m_pRenderTargetView_Main(nullptr)
		 , m_pRenderTargetBuffer_Game(nullptr)
		 , m_pRenderTargetView_Game(nullptr)
		 , m_pShaderResourceView_Game(nullptr)
	     , m_pRenderTargetBuffer_Camera(nullptr)
	     , m_pRenderTargetView_Camera(nullptr)
	     , m_pShaderResourceView_Camera(nullptr)
{
	m_initializeStatus = InitializeDirectX(width, height);
	if (FAILED(m_initializeStatus))
	{
		LOG_HRESULT(m_initializeStatus, "Graphics::InitializeDirectX", __FILE__, std::to_string(__LINE__));
	}
	else InitializeGpuTimers();
}
Graphics::Graphics(Window* pWindow)
		 : Graphics(pWindow->GetWindowHandle(), pWindow->GetWindowWidth(), pWindow->GetWindowHeight())
{}
Graphics::~Graphics()
{
	for (auto& slot : m_gpuTimers)
	{
		DELETE_RESOURCE(slot.disjoint);
		DELETE_RESOURCE(slot.begin);
		DELETE_RESOURCE(slot.end);
	}
	DELETE_RESOURCE(m_composite);
    DELETE_RESOURCE(m_wire);
    DELETE_RESOURCE(m_idPixel);
    DELETE_RESOURCE(m_idTarget.render);
    DELETE_RESOURCE(m_idTarget.sample);
	DELETE_RESOURCE(m_hdrGame.render);
	DELETE_RESOURCE(m_hdrGame.sample);
	DELETE_RESOURCE(m_hdrCamera.render);
	DELETE_RESOURCE(m_hdrCamera.sample);
	DELETE_RESOURCE(m_pRenderTargetView_Main);
	DELETE_RESOURCE(m_pRenderTargetView_Game);
	DELETE_RESOURCE(m_pRenderTargetView_Camera);
	DELETE_RESOURCE(m_pRenderTargetBuffer_Main);
	DELETE_RESOURCE(m_pRenderTargetBuffer_Game);
	DELETE_RESOURCE(m_pRenderTargetBuffer_Camera);
	DELETE_RESOURCE(m_pShaderResourceView_Game);
	DELETE_RESOURCE(m_pShaderResourceView_Camera);
	DELETE_RESOURCE(m_pDepthStencilViewGame);
	DELETE_RESOURCE(m_pDepthStencilViewCamera);
	DELETE_RESOURCE(m_pDepthStencilBufferGame);
	DELETE_RESOURCE(m_pDepthStencilBufferCamera);
	BOOL fullScreenState{ false };
	if (m_pSwapChain && SUCCEEDED(m_pSwapChain->GetFullscreenState(&fullScreenState, NULL)) && fullScreenState)
		m_pSwapChain->SetFullscreenState(false, NULL);
	DELETE_RESOURCE(m_pSwapChain);
	DELETE_RESOURCE(m_pDevice);
	if (m_pDeviceContext)
	{
		m_pDeviceContext->ClearState();
		m_pDeviceContext->Flush();
		m_pDeviceContext->Release();
	}
	DELETE_RESOURCE(m_pDXGIFactory);
}

HRESULT Graphics::InitializeDirectX(const int width, const int height)
{
	HRESULT hr{};
	
	// *************************************************************
	// Create Device and Device context, using hardware acceleration
	// *************************************************************
	hr = CreateDevice_Context();
	if (FAILED(hr))
		return hr;

	// *************************************************************
	// Create DXGI Factory to create the SwapChain based on hardware
	// *************************************************************
	hr = CreateFactory();
	if (FAILED(hr))
		return hr;

	// *************************************************************
	// Create SwapChain
	// *************************************************************
	hr = CreateSwapChain(width, height);
	if (FAILED(hr))
		return hr;

	// *************************************************************
	// Create Depth/Stencil Buffer and View
	// *************************************************************
	hr = CreateDepth_Stencil_Resources(width, height);
	if (FAILED(hr))
		return hr;

	// *************************************************************
	// Create Depth/Stencil Buffer and View
	// *************************************************************
	hr = CreateDepth_Stencil_Resources2(width, height);
	if (FAILED(hr))
		return hr;

	// *************************************************************
	// Create Render target Buffer - Main window
	// *************************************************************
	hr = CreateRenderTarget_Main();
	if (FAILED(hr))
		return hr;

	// *************************************************************
	// Create Render target Buffer - Game window
	// *************************************************************
	hr = CreateRenderTarget_Game(width, height);
	if (FAILED(hr))
		return hr;

	// *************************************************************
	// Create Render target Buffer - Game window
	// *************************************************************
	hr = CreateRenderTarget_Camera(width, height);
	if (FAILED(hr))
		return hr;

	// *************************************************************
	// Create Depth/Stencil Buffer and View for the game window
	// *************************************************************
	hr = CreateShaderResourceView_Game();
	if (FAILED(hr))
		return hr;

	// *************************************************************
	// Create Depth/Stencil Buffer and View for the camera window
	// *************************************************************
	hr = CreateShaderResourceView_Camera();
	if (FAILED(hr))
		return hr;
	hr = CreateHdrTarget(static_cast<UINT>(width), static_cast<UINT>(height), m_hdrGame);
	if (FAILED(hr)) return hr;
	hr = CreateHdrTarget(static_cast<UINT>(width), static_cast<UINT>(height), m_hdrCamera);
	if (FAILED(hr)) return hr;
	m_idWidth=static_cast<UINT>(width);
    m_idHeight=static_cast<UINT>(height);
    D3D11_RASTERIZER_DESC wire{};
    wire.FillMode=D3D11_FILL_WIREFRAME;
    wire.CullMode=D3D11_CULL_NONE;
    wire.DepthClipEnable=TRUE;
    hr=m_pDevice->CreateRasterizerState(&wire,&m_wire);
    if(FAILED(hr))return hr;
    hr=CreateHdrTarget(m_idWidth,m_idHeight,m_idTarget,DXGI_FORMAT_R32_UINT);
    if(FAILED(hr)) return hr;
    D3D11_TEXTURE2D_DESC pixel{};
    pixel.Width=pixel.Height=pixel.MipLevels=pixel.ArraySize=pixel.SampleDesc.Count=1;
    pixel.Format=DXGI_FORMAT_R32_UINT;
    pixel.Usage=D3D11_USAGE_STAGING;
    pixel.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
    hr=m_pDevice->CreateTexture2D(&pixel,nullptr,&m_idPixel);
    if(FAILED(hr)) return hr;
    m_composite = Material::LoadEffect(m_pDevice, "../VanaheimEngine/Resources/Shaders/ToneMap.fx");
	if (!m_composite || !m_composite->IsValid()) return E_FAIL;

	// *************************************************************
	// Bind the views to the output merger stage
	// *************************************************************
	m_pDeviceContext->OMSetRenderTargets(1, &m_pRenderTargetView_Main, m_pDepthStencilViewGame);
	
	// *************************************************************
	// Set Viewport
	// *************************************************************
	D3D11_VIEWPORT viewPort{};
	viewPort.Width = static_cast<float>(width);
	viewPort.Height = static_cast<float>(height);
	viewPort.TopLeftX = 0.f;
	viewPort.TopLeftY = 0.f;
	viewPort.MinDepth = 0.f;
	viewPort.MaxDepth = 1.f;
	m_pDeviceContext->RSSetViewports(1, &viewPort);

	//m_pSwapChain->SetFullscreenState(true, NULL);

	return hr;
}
HRESULT Graphics::CreateDevice_Context()
{
	uint32_t createDeviceFlags{ 0 };
	D3D_FEATURE_LEVEL featureLevel{ D3D_FEATURE_LEVEL_11_0 };
	#if defined(DEBUG) || defined(_DEBUG)
		createDeviceFlags = D3D11_CREATE_DEVICE_DEBUG;
	#endif

	// Creating device
	/* D3D11CreateDevice - Parameters */
	IDXGIAdapter* pAdapter{ 0 };
	m_smokeCapture = GetEnvironmentVariableA("VANAHEIM_SMOKE", nullptr, 0) != 0;
    const bool cinematicProbe=GetEnvironmentVariableA("VANAHEIM_CINEMATIC_PROBE",nullptr,0) &&
        GetEnvironmentVariableA("GITHUB_ACTIONS",nullptr,0);
    D3D_DRIVER_TYPE driverType = (m_smokeCapture || cinematicProbe) ? D3D_DRIVER_TYPE_WARP : D3D_DRIVER_TYPE_HARDWARE;
	HMODULE software{ 0 };
	UINT flags{ createDeviceFlags };
	const D3D_FEATURE_LEVEL* pFeatureLevels{ 0 };
	UINT featureLevels{ 0 };
	UINT sdkVersion{ D3D11_SDK_VERSION };
	ID3D11Device** ppDevice{ &m_pDevice };
	D3D_FEATURE_LEVEL* pFeatureLevel{ &featureLevel };
	ID3D11DeviceContext** ppImmediateContext{ &m_pDeviceContext };

	// Explanation for all parameters in link below
	// Reference: https://docs.microsoft.com/en-us/windows/win32/api/d3d11/nf-d3d11-d3d11createdevice
	HRESULT hr = D3D11CreateDevice(pAdapter, driverType, software, flags, pFeatureLevels, featureLevels, sdkVersion, ppDevice, pFeatureLevel, ppImmediateContext);
	if (FAILED(hr) && driverType == D3D_DRIVER_TYPE_HARDWARE)
		hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, flags, nullptr, 0, sdkVersion, ppDevice, pFeatureLevel, ppImmediateContext);
	return hr;
}
HRESULT Graphics::CreateFactory()
{
	/* CreateDXGIFactory - Parameters */
	REFIID riid1{ __uuidof(IDXGIFactory) };
	void** ppFactory{ reinterpret_cast<void**>(&m_pDXGIFactory) };		// const??

	// Explanation for all parameters in link below
	// Reference: https://docs.microsoft.com/en-us/windows/win32/api/dxgi/nf-dxgi-createdxgifactory
	return CreateDXGIFactory(riid1, ppFactory);
}
HRESULT Graphics::CreateSwapChain(const int width, const int height)
{
	// Create SwapChain descriptor
	DXGI_SWAP_CHAIN_DESC swapChainDesc{};
	swapChainDesc.BufferDesc.Width = width;
	swapChainDesc.BufferDesc.Height = height;
	swapChainDesc.BufferDesc.RefreshRate.Numerator = 60;
	swapChainDesc.BufferDesc.RefreshRate.Denominator = 1;
	swapChainDesc.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;	// UNORM = unsigned normalized integer
	swapChainDesc.BufferDesc.ScanlineOrdering = DXGI_MODE_SCANLINE_ORDER_UNSPECIFIED;
	swapChainDesc.BufferDesc.Scaling = DXGI_MODE_SCALING_UNSPECIFIED;
	swapChainDesc.SampleDesc.Count = 1;
	swapChainDesc.SampleDesc.Quality = 0;
	swapChainDesc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
	swapChainDesc.BufferCount = 1;
	swapChainDesc.Windowed = true;
	swapChainDesc.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
	swapChainDesc.Flags = 0;
	swapChainDesc.OutputWindow = m_Window;

	// Create SwapChain and hook it into the handle of the SDL window
	/* CreateDXGIFactory - Parameters */
	IUnknown* pDevice{ m_pDevice };
	DXGI_SWAP_CHAIN_DESC* pSwapChainDesc{ &swapChainDesc };
	IDXGISwapChain** ppSwapChain{ &m_pSwapChain };

	// Explanation for all parameters in link below
	// Reference: https://docs.microsoft.com/en-us/windows/win32/api/dxgi/nf-dxgi-idxgifactory-createswapchain
	return m_pDXGIFactory->CreateSwapChain(pDevice, pSwapChainDesc, ppSwapChain);
}
HRESULT Graphics::CreateDepth_Stencil_Resources(const int width, const int height)
{
	HRESULT hr{};

	// Create SwapChain descriptor
	D3D11_TEXTURE2D_DESC depthStencilDesc{};
	depthStencilDesc.Width = width;
	depthStencilDesc.Height = height;
	depthStencilDesc.MipLevels = 1;
	depthStencilDesc.ArraySize = 1;
	depthStencilDesc.Format = DXGI_FORMAT_D24_UNORM_S8_UINT;
	depthStencilDesc.SampleDesc.Count = 1;
	depthStencilDesc.SampleDesc.Quality = 0;
	depthStencilDesc.Usage = D3D11_USAGE_DEFAULT;
	depthStencilDesc.BindFlags = D3D11_BIND_DEPTH_STENCIL;
	depthStencilDesc.CPUAccessFlags = 0;
	depthStencilDesc.MiscFlags = 0;

	// Describe resource view for depth/stencil buffer
	D3D11_DEPTH_STENCIL_VIEW_DESC depthStencilViewDesc{};
	depthStencilViewDesc.Format = depthStencilDesc.Format;
	depthStencilViewDesc.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;
	depthStencilViewDesc.Texture2D.MipSlice = 0;

	// Create Texture2D
	/* CreateTexture2D - Parameters */
	const D3D11_TEXTURE2D_DESC* pDepthStencilDesc{ &depthStencilDesc };
	const D3D11_SUBRESOURCE_DATA* pInitialData{ NULL };
	ID3D11Texture2D** ppTexture2D{ &m_pDepthStencilBufferGame };

	// Explanation for all parameters in link below
	// Reference: https://docs.microsoft.com/en-us/windows/win32/api/d3d11/nf-d3d11-id3d11device-createtexture2d
	hr = m_pDevice->CreateTexture2D(pDepthStencilDesc, pInitialData, ppTexture2D);
	if (FAILED(hr))
		return hr;

	// Create DepthStencilView
	/* CreateDXGIFactory - Parameters */
	ID3D11Resource* pDepthStencilBuffer{ m_pDepthStencilBufferGame };
	const D3D11_DEPTH_STENCIL_VIEW_DESC* pDepthStencilViewDesc{ &depthStencilViewDesc };
	ID3D11DepthStencilView** ppDepthStencilView{ &m_pDepthStencilViewGame };

	// Explanation for all parameters in link below
	// Reference: https://docs.microsoft.com/en-us/windows/win32/api/d3d11/nf-d3d11-id3d11device-createdepthstencilview
	return m_pDevice->CreateDepthStencilView(pDepthStencilBuffer, pDepthStencilViewDesc, ppDepthStencilView);
}
HRESULT Graphics::CreateDepth_Stencil_Resources2(const int width, const int height)
{
	HRESULT hr{};

	// Create SwapChain descriptor
	D3D11_TEXTURE2D_DESC depthStencilDesc{};
	depthStencilDesc.Width = width;
	depthStencilDesc.Height = height;
	depthStencilDesc.MipLevels = 1;
	depthStencilDesc.ArraySize = 1;
	depthStencilDesc.Format = DXGI_FORMAT_D24_UNORM_S8_UINT;
	depthStencilDesc.SampleDesc.Count = 1;
	depthStencilDesc.SampleDesc.Quality = 0;
	depthStencilDesc.Usage = D3D11_USAGE_DEFAULT;
	depthStencilDesc.BindFlags = D3D11_BIND_DEPTH_STENCIL;
	depthStencilDesc.CPUAccessFlags = 0;
	depthStencilDesc.MiscFlags = 0;

	// Describe resource view for depth/stencil buffer
	D3D11_DEPTH_STENCIL_VIEW_DESC depthStencilViewDesc{};
	depthStencilViewDesc.Format = depthStencilDesc.Format;
	depthStencilViewDesc.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;
	depthStencilViewDesc.Texture2D.MipSlice = 0;

	// Create Texture2D
	/* CreateTexture2D - Parameters */
	const D3D11_TEXTURE2D_DESC* pDepthStencilDesc{ &depthStencilDesc };
	const D3D11_SUBRESOURCE_DATA* pInitialData{ NULL };
	ID3D11Texture2D** ppTexture2D{ &m_pDepthStencilBufferCamera };

	// Explanation for all parameters in link below
	// Reference: https://docs.microsoft.com/en-us/windows/win32/api/d3d11/nf-d3d11-id3d11device-createtexture2d
	hr = m_pDevice->CreateTexture2D(pDepthStencilDesc, pInitialData, ppTexture2D);
	if (FAILED(hr))
		return hr;

	// Create DepthStencilView
	/* CreateDXGIFactory - Parameters */
	ID3D11Resource* pDepthStencilBuffer{ m_pDepthStencilBufferCamera };
	const D3D11_DEPTH_STENCIL_VIEW_DESC* pDepthStencilViewDesc{ &depthStencilViewDesc };
	ID3D11DepthStencilView** ppDepthStencilView{ &m_pDepthStencilViewCamera };

	// Explanation for all parameters in link below
	// Reference: https://docs.microsoft.com/en-us/windows/win32/api/d3d11/nf-d3d11-id3d11device-createdepthstencilview
	return m_pDevice->CreateDepthStencilView(pDepthStencilBuffer, pDepthStencilViewDesc, ppDepthStencilView);
}
HRESULT Graphics::CreateRenderTarget_Main()
{
	HRESULT hr{};

	// Create RenderTargetBuffer
	/* GetBuffer - Parameters */
	UINT buffer{ 0 };
	REFIID riid2{ __uuidof(ID3D11Texture2D) };
	void** ppSurface{ reinterpret_cast<void**>(&m_pRenderTargetBuffer_Main) };

	// Explanation for all parameters in link below
	// Reference: https://docs.microsoft.com/en-us/windows/win32/api/dxgi/nf-dxgi-idxgiswapchain-getbuffer
	hr = m_pSwapChain->GetBuffer(buffer, riid2, ppSurface);
	if (FAILED(hr))
		return hr;

	// Create RendertargetView
	/* CreateRenderTargetView - Parameters */
	ID3D11Resource* pRenderTargetBuffer{ m_pRenderTargetBuffer_Main };
	const D3D11_RENDER_TARGET_VIEW_DESC* pRenderTargetViewDesc{ NULL };
	ID3D11RenderTargetView** ppRTView{ &m_pRenderTargetView_Main };

	// Explanation for all parameters in link below
	// Reference: https://docs.microsoft.com/en-us/windows/win32/api/d3d11/nf-d3d11-id3d11device-createrendertargetview
	return m_pDevice->CreateRenderTargetView(pRenderTargetBuffer, pRenderTargetViewDesc, ppRTView);
}
HRESULT Graphics::CreateRenderTarget_Game(const int width, const int height)
{
	HRESULT hr{};

	// Create texture descriptor
	D3D11_TEXTURE2D_DESC textureDesc;
	ZeroMemory(&textureDesc, sizeof(textureDesc));
	textureDesc.Width = width;
	textureDesc.Height = height;
	textureDesc.MipLevels = 1;
	textureDesc.ArraySize = 1;
	textureDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
	textureDesc.SampleDesc.Count = 1;
	textureDesc.SampleDesc.Quality = 0;
	textureDesc.Usage = D3D11_USAGE_DEFAULT;
	textureDesc.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
	textureDesc.CPUAccessFlags = 0;
	textureDesc.MiscFlags = 0;

	// Create Shader resource view
	/* CreateShaderResourceView - Parameters */
	const D3D11_TEXTURE2D_DESC* pDesc{ &textureDesc };
	const D3D11_SUBRESOURCE_DATA* pInitialData{ nullptr };
	ID3D11Texture2D** ppTexture2D{ &m_pRenderTargetBuffer_Game };

	// Explanation for all parameters in link below
	// Reference: https://docs.microsoft.com/en-us/windows/win32/api/d3d11/nf-d3d11-id3d11device-createtexture2d
	hr = m_pDevice->CreateTexture2D(pDesc, pInitialData, ppTexture2D);
	if (FAILED(hr))
		return hr;

	// Create render target view
	/* CreateRenderTargetView - Parameters */
	ID3D11Resource* pResource{ m_pRenderTargetBuffer_Game };
	const D3D11_RENDER_TARGET_VIEW_DESC* pDescRTV{ nullptr };
	ID3D11RenderTargetView** ppRTView{ &m_pRenderTargetView_Game };
	// Explanation for all parameters in link below
	// Reference: https://docs.microsoft.com/en-us/windows/win32/api/d3d11/nf-d3d11-id3d11device-createrendertargetview
	return m_pDevice->CreateRenderTargetView(pResource, pDescRTV, ppRTView);
}
HRESULT Graphics::CreateRenderTarget_Camera(const int width, const int height)
{
	HRESULT hr{};

	// Create texture descriptor
	D3D11_TEXTURE2D_DESC textureDesc;
	ZeroMemory(&textureDesc, sizeof(textureDesc));
	textureDesc.Width = width;
	textureDesc.Height = height;
	textureDesc.MipLevels = 1;
	textureDesc.ArraySize = 1;
	textureDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
	textureDesc.SampleDesc.Count = 1;
	textureDesc.SampleDesc.Quality = 0;
	textureDesc.Usage = D3D11_USAGE_DEFAULT;
	textureDesc.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
	textureDesc.CPUAccessFlags = 0;
	textureDesc.MiscFlags = 0;

	// Create Shader resource view
	/* CreateShaderResourceView - Parameters */
	const D3D11_TEXTURE2D_DESC* pDesc{ &textureDesc };
	const D3D11_SUBRESOURCE_DATA* pInitialData{ nullptr };
	ID3D11Texture2D** ppTexture2D{ &m_pRenderTargetBuffer_Camera };

	// Explanation for all parameters in link below
	// Reference: https://docs.microsoft.com/en-us/windows/win32/api/d3d11/nf-d3d11-id3d11device-createtexture2d
	hr = m_pDevice->CreateTexture2D(pDesc, pInitialData, ppTexture2D);
	if (FAILED(hr))
		return hr;

	// Create render target view
	/* CreateRenderTargetView - Parameters */
	ID3D11Resource* pResource{ m_pRenderTargetBuffer_Camera };
	const D3D11_RENDER_TARGET_VIEW_DESC* pDescRTV{ nullptr };
	ID3D11RenderTargetView** ppRTView{ &m_pRenderTargetView_Camera };
	// Explanation for all parameters in link below
	// Reference: https://docs.microsoft.com/en-us/windows/win32/api/d3d11/nf-d3d11-id3d11device-createrendertargetview
	return m_pDevice->CreateRenderTargetView(pResource, pDescRTV, ppRTView);
}
HRESULT Graphics::CreateShaderResourceView_Game()
{
	// Create Shader resource view
	/* CreateShaderResourceView - Parameters */
	ID3D11Resource* pResource{ m_pRenderTargetBuffer_Game };
	const D3D11_SHADER_RESOURCE_VIEW_DESC* pDesc{ nullptr };
	ID3D11ShaderResourceView** ppSRView{ &m_pShaderResourceView_Game };

	// Explanation for all parameters in link below
	// Reference: https://docs.microsoft.com/en-us/windows/win32/api/d3d11/nf-d3d11-id3d11device-createshaderresourceview
	return m_pDevice->CreateShaderResourceView(pResource, pDesc, ppSRView);
}
HRESULT Graphics::CreateShaderResourceView_Camera()
{
	// Create Shader resource view
	/* CreateShaderResourceView - Parameters */
	ID3D11Resource* pResource{ m_pRenderTargetBuffer_Camera };
	const D3D11_SHADER_RESOURCE_VIEW_DESC* pDesc{ nullptr };
	ID3D11ShaderResourceView** ppSRView{ &m_pShaderResourceView_Camera };

	// Explanation for all parameters in link below
	// Reference: https://docs.microsoft.com/en-us/windows/win32/api/d3d11/nf-d3d11-id3d11device-createshaderresourceview
	return m_pDevice->CreateShaderResourceView(pResource, pDesc, ppSRView);
}

void Graphics::ClearBackbuffer()
{
	m_drawCalls = 0;
	m_submittedIndices = 0;
	BeginGpuTimer();
	m_pDeviceContext->ClearRenderTargetView(m_pRenderTargetView_Main, reinterpret_cast<const float*>(&DirectX::Colors::Black));
	const float emptyScene[4] = {0,0,0,0};
	m_pDeviceContext->ClearRenderTargetView(m_hdrGame.render, emptyScene);
	m_pDeviceContext->ClearRenderTargetView(m_hdrCamera.render, emptyScene);
	m_pDeviceContext->ClearRenderTargetView(m_pRenderTargetView_Game, reinterpret_cast<const float*>(&DirectX::Colors::Black));
	m_pDeviceContext->ClearRenderTargetView(m_pRenderTargetView_Camera, reinterpret_cast<const float*>(&DirectX::Colors::Black));
	m_pDeviceContext->ClearDepthStencilView(m_pDepthStencilViewGame, D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 1.0f, 0);
	m_pDeviceContext->ClearDepthStencilView(m_pDepthStencilViewCamera, D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 1.0f, 0);
}
void Graphics::PresentBackbuffer()
{
	EndGpuTimer();
    if(m_smokeCapture && m_smokeFrame==1 && GetEnvironmentVariableA("VANAHEIM_SMOKE_PLAY",nullptr,0)){
        const HRESULT captured=CaptureTarget(m_pRenderTargetBuffer_Main,"smoke-launch.bmp");
        if(FAILED(captured)){m_presentStatus=captured;return;}
    }
    if (m_smokeCapture && (++m_smokeFrame==3 || m_smokeFrame==5 || m_smokeFrame==8 || m_smokeFrame==11))
    {
        const HRESULT captured=CaptureTarget(m_pRenderTargetBuffer_Main,m_smokeFrame==8?"smoke-catalog.bmp":m_smokeFrame==5?"smoke-commands.bmp":m_smokeFrame==3?"smoke-history-panel.bmp":"smoke-editor.bmp");
        if (FAILED(captured)) { m_presentStatus=captured; return; }
    }
    m_presentStatus = m_pSwapChain->Present(0, DXGI_PRESENT_DO_NOT_WAIT);
    profiler.current.draws=m_drawCalls;
    profiler.current.indices=m_submittedIndices;
    profiler.current.status=static_cast<std::int32_t>(m_presentStatus);
}

unsigned Graphics::RegisterVisible(GameObject* object)
{
    if(!m_collectIds || !object) return 0;
    m_visible.push_back({object,object->Lifetime()});
    const auto id=static_cast<unsigned>(m_visible.size());
    if(!gameView && std::find(m_selectedObjects.begin(),m_selectedObjects.end(),object)!=m_selectedObjects.end()){
        m_selectedId=0x40000000u;
        return id|m_selectedId;
    }
    return id;
}

// Only read one texel on a click. IDs are local to the last main-camera pass.
GameObject* Graphics::Pick(float u,float v)
{
    if(!(u>=0 && v>=0 && u<1 && v<1) || !m_idPixel || m_collectIds) return nullptr;
    const UINT x=(std::min)(UINT(u*m_idWidth),m_idWidth-1);
    const UINT y=(std::min)(UINT(v*m_idHeight),m_idHeight-1);
    const D3D11_BOX box{x,y,0,x+1,y+1,1};
    ID3D11Resource* image=nullptr;
    m_idTarget.sample->GetResource(&image);
    m_pDeviceContext->CopySubresourceRegion(m_idPixel,0,0,0,0,image,0,&box);
    image->Release();
    D3D11_MAPPED_SUBRESOURCE mapped{};
    if(FAILED(m_pDeviceContext->Map(m_idPixel,0,D3D11_MAP_READ,0,&mapped))) return nullptr;
    const UINT id=*static_cast<const UINT*>(mapped.pData)&0x3fffffffu;
    m_pDeviceContext->Unmap(m_idPixel,0);
    if(!id || id>m_visible.size()) return nullptr;
    const auto& hit=m_visible[id-1];
    return hit.life.expired() || hit.object->GetToBeRemoved()?nullptr:hit.object;
}

std::vector<GameObject*> Graphics::PickRect(float left,float top,float right,float bottom)
{
    std::vector<GameObject*> hits;
    if(!m_idPixel || m_collectIds || left>=right || top>=bottom)return hits;
    auto edge=[](float v,UINT n){return UINT((std::max)(0.f,(std::min)(1.f,v))*n);};
    D3D11_BOX rect{edge(left,m_idWidth),edge(top,m_idHeight),0,edge(right,m_idWidth),edge(bottom,m_idHeight),1};
    if(rect.right<=rect.left || rect.bottom<=rect.top)return hits;
    D3D11_TEXTURE2D_DESC desc{};
    m_idPixel->GetDesc(&desc);
    desc.Width=rect.right-rect.left;desc.Height=rect.bottom-rect.top;
    std::vector<bool> flags(m_visible.size());
    hits.reserve(m_visible.size());
    ID3D11Texture2D* staging=nullptr;
    if(FAILED(m_pDevice->CreateTexture2D(&desc,nullptr,&staging)))return hits;
    ID3D11Resource* image=nullptr;
    m_idTarget.sample->GetResource(&image);
    m_pDeviceContext->CopySubresourceRegion(staging,0,0,0,0,image,0,&rect);
    image->Release();
    D3D11_MAPPED_SUBRESOURCE mapped{};
    if(SUCCEEDED(m_pDeviceContext->Map(staging,0,D3D11_MAP_READ,0,&mapped))){
        for(UINT y=0;y<desc.Height;y++){
            auto* row=reinterpret_cast<const UINT*>(static_cast<const BYTE*>(mapped.pData)+mapped.RowPitch*y);
            for(UINT x=0;x<desc.Width;x++){
                const auto id=row[x]&0x3fffffffu;
                if(id && id<=flags.size())flags[id-1]=true;
            }
        }
        m_pDeviceContext->Unmap(staging,0);
    }
    staging->Release();
    for(size_t i=0;i<flags.size();i++)if(flags[i] && !m_visible[i].life.expired() && !m_visible[i].object->GetToBeRemoved())
        hits.push_back(m_visible[i].object);
    return hits;
}

void Graphics::SetGameRenderTarget()
{
	ID3D11ShaderResourceView* pShaderRSV{ NULL };
	m_pDeviceContext->PSSetShaderResources(0, 1, &pShaderRSV);
	m_collectIds=true;
    m_visible.clear();
    m_selectedId=0;
    const float clear[4]{};
    m_pDeviceContext->ClearRenderTargetView(m_idTarget.render,clear);
    ID3D11RenderTargetView* outputs[]={m_hdrGame.render,m_idTarget.render};
    m_pDeviceContext->OMSetRenderTargets(2,outputs,m_pDepthStencilViewGame);
}
void Graphics::SetCameraRenderTarget()
{
	ID3D11ShaderResourceView* pShaderRSV{ NULL };
	m_pDeviceContext->PSSetShaderResources(0, 1, &pShaderRSV);
	m_pDeviceContext->OMSetRenderTargets(1, &m_hdrCamera.render, m_pDepthStencilViewCamera);
}
void Graphics::SetMainRenderTarget()
{
	m_pDeviceContext->OMSetRenderTargets(1, &m_pRenderTargetView_Main, m_pDepthStencilViewGame);
}

// A synchronous readback is intentionally restricted to smoke testing, never the frame loop.
HRESULT Graphics::CaptureTarget(ID3D11Texture2D* target, const char* path) const
{
	if (!IsReady() || !target) return E_UNEXPECTED;
	D3D11_TEXTURE2D_DESC desc{};
	target->GetDesc(&desc);
	desc.Usage = D3D11_USAGE_STAGING;
	desc.BindFlags = 0;
	desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
	ID3D11Texture2D* staging = nullptr;
	HRESULT hr = m_pDevice->CreateTexture2D(&desc, nullptr, &staging);
	if (FAILED(hr)) return hr;
	m_pDeviceContext->CopyResource(staging, target);
	D3D11_MAPPED_SUBRESOURCE mapped{};
	hr = m_pDeviceContext->Map(staging, 0, D3D11_MAP_READ, 0, &mapped);
	if (SUCCEEDED(hr))
	{
		unsigned int litPixels = 0;
		BITMAPFILEHEADER file{};
		BITMAPINFOHEADER info{};
		file.bfType = 0x4D42;
		file.bfOffBits = sizeof(file) + sizeof(info);
		file.bfSize = file.bfOffBits + desc.Width * desc.Height * 4;
		info.biSize = sizeof(info);
		info.biWidth = static_cast<LONG>(desc.Width);
		info.biHeight = -static_cast<LONG>(desc.Height);
		info.biPlanes = 1;
		info.biBitCount = 32;
		info.biCompression = BI_RGB;
		std::ofstream image(path, std::ios::binary);
		image.write(reinterpret_cast<const char*>(&file), sizeof(file));
		image.write(reinterpret_cast<const char*>(&info), sizeof(info));
		std::vector<unsigned char> bgra(desc.Width * 4);
		for (UINT y = 0; y < desc.Height; ++y)
		{
			const auto* row = static_cast<const unsigned char*>(mapped.pData) + y * mapped.RowPitch;
			for (UINT x = 0; x < desc.Width; ++x)
			{
				if (row[4*x] > 4 || row[4*x+1] > 4 || row[4*x+2] > 4) ++litPixels;
				bgra[4*x] = row[4*x+2];
				bgra[4*x+1] = row[4*x+1];
				bgra[4*x+2] = row[4*x];
				bgra[4*x+3] = 255;
			}
			image.write(reinterpret_cast<const char*>(bgra.data()), bgra.size());
		}
		m_pDeviceContext->Unmap(staging, 0);
		// Prove that the scene target is not just the black clear color.
		if (litPixels < 100 || !image.good()) hr = E_FAIL;
	}
	staging->Release();
    return hr;
}


HRESULT Graphics::ReadPlayTarget(const std::function<bool(const std::uint8_t*,unsigned,unsigned,std::size_t)>& consume) const
{
    if(!IsReady() || !m_pRenderTargetBuffer_Game)return E_UNEXPECTED;
    D3D11_TEXTURE2D_DESC desc{};
    m_pRenderTargetBuffer_Game->GetDesc(&desc);
    if(desc.Format!=DXGI_FORMAT_R8G8B8A8_UNORM || desc.SampleDesc.Count!=1)return E_NOTIMPL;
    desc.Usage=D3D11_USAGE_STAGING;
    desc.BindFlags=0;
    desc.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
    desc.MiscFlags=0;
    Microsoft::WRL::ComPtr<ID3D11Texture2D> staging;
    auto hr=m_pDevice->CreateTexture2D(&desc,nullptr,staging.GetAddressOf());
    if(FAILED(hr))return hr;
    m_pDeviceContext->CopyResource(staging.Get(),m_pRenderTargetBuffer_Game);
    D3D11_MAPPED_SUBRESOURCE mapped{};
    hr=m_pDeviceContext->Map(staging.Get(),0,D3D11_MAP_READ,0,&mapped);
    if(FAILED(hr))return hr;
    struct Mapping {
        ID3D11DeviceContext* context;
        ID3D11Texture2D* texture;
        ~Mapping(){context->Unmap(texture,0);}
    } mapping{m_pDeviceContext,staging.Get()};

    return consume(static_cast<const std::uint8_t*>(mapped.pData),desc.Width,desc.Height,mapped.RowPitch)?S_OK:E_FAIL;
}

HRESULT Graphics::WritePlayScreenshot(unsigned width, unsigned height) const
{
    namespace fs=std::filesystem;
    if(!ScreenshotImage::SizeValid(width,height))return E_INVALIDARG;
    std::error_code ec;
    auto folder=fs::current_path(ec)/L"Screenshots";
    if(ec)return E_FAIL;
    fs::create_directories(folder,ec);
    if(ec)return E_FAIL;
    const auto name=L"game-"+std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(GetTickCount64())+L".bmp";
    const auto finalPath=folder/name;
    // The OS reserves a unique same-directory write target. Never replace a
    // previous screenshot and never leave a partially written final image.
    wchar_t temporary[MAX_PATH]{};
    if(!GetTempFileNameW(folder.c_str(),L"vsh",0,temporary))return HRESULT_FROM_WIN32(GetLastError());
    struct TempFile {
        const wchar_t* name;
        ~TempFile(){DeleteFileW(name);}
    } cleanup{temporary};
    std::ofstream out(fs::path(temporary),std::ios::binary|std::ios::trunc);
    const bool saved=out && SUCCEEDED(ReadPlayTarget([&](const std::uint8_t* src,unsigned sw,unsigned sh,std::size_t pitch){
        return ScreenshotImage::WriteBmp(out,src,sw,sh,pitch,width,height);
    }));
    out.close();
    if(!saved || !out)return E_FAIL;
    if(!MoveFileExW(temporary,finalPath.c_str(),MOVEFILE_WRITE_THROUGH))return HRESULT_FROM_WIN32(GetLastError());
    return S_OK;
}


namespace {
struct CinematicState {
    CinematicAvi::Timeline timeline;
    std::chrono::steady_clock::time_point start{};
    bool recording=false;
    const char* status="";
};
CinematicState& Recorder(){static CinematicState state;return state;}

unsigned ClipElapsed(const CinematicState& s){
    const auto value=std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now()-s.start).count();
    return static_cast<unsigned>(std::min<long long>(value,10000));
}

bool ExportClip(const CinematicAvi::Timeline& movie){
    namespace fs=std::filesystem;
    std::error_code ec;
    const auto folder=fs::current_path(ec)/L"Recordings";
    if(ec)return false;
    fs::create_directories(folder,ec);
    if(ec)return false;
    const auto stem=L"game-"+std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(GetTickCount64());
    const auto clip=folder/(stem+L".avi"), timing=folder/(stem+L".csv");
    struct Temp {
        wchar_t file[MAX_PATH]{};
        ~Temp(){if(*file)DeleteFileW(file);}
    } videoTmp, timingTmp;
    if(!GetTempFileNameW(folder.c_str(),L"vav",0,videoTmp.file) ||
       !GetTempFileNameW(folder.c_str(),L"vts",0,timingTmp.file))return false;
    std::ofstream video(fs::path(videoTmp.file),std::ios::binary|std::ios::trunc);
    const bool encoded=video && CinematicAvi::Write(video,movie.samples,movie.slots);
    video.close();
    if(!encoded || !video)return false;
    std::ofstream csv(fs::path(timingTmp.file),std::ios::trunc);
    csv<<"frame,output_ms,source_elapsed_ms,repeated\n";
    for(unsigned i=0;i<movie.slots.size();++i)
        csv<<i<<','<<i*CinematicAvi::IntervalMs<<','<<movie.samples[movie.slots[i]].elapsedMs
            <<','<<(i>0 && movie.slots[i]==movie.slots[i-1])<<'\n';
    csv.close();
    if(!csv || !MoveFileExW(timingTmp.file,timing.c_str(),MOVEFILE_WRITE_THROUGH))return false;
    if(!MoveFileExW(videoTmp.file,clip.c_str(),MOVEFILE_WRITE_THROUGH)){
        DeleteFileW(timing.c_str());
        return false;
    }
    return true;
}
}

void Graphics::ShowCinematic(bool play)
{
    if(m_smokeCapture)return; // Existing screenshot/editor smoke keeps its original timing.
    const bool probe=GetEnvironmentVariableA("VANAHEIM_CINEMATIC_PROBE",nullptr,0) &&
                     GetEnvironmentVariableA("GITHUB_ACTIONS",nullptr,0);
    if(!probe && !ImGui::GetCurrentContext())return;
    auto& s=Recorder();
    const auto start=[&]{
        s.timeline={};
        s.start=std::chrono::steady_clock::now();
        s.recording=true;
        s.status="Recording";
    };
    const auto stop=[&]{
        s.timeline.Finish(ClipElapsed(s));
        const auto ok=ExportClip(s.timeline);
        s.recording=false;
        s.timeline={};
        s.status=ok?"Saved silent AVI and timing CSV in Recordings.":
                    "Recording could not be saved. Check free disk space and folder access.";
        if(probe)PostQuitMessage(ok?0:84);
    };
    bool toggle=false;
    if(!probe && play){
        auto& io=ImGui::GetIO();
        toggle=!io.WantTextInput && io.KeyCtrl && io.KeyShift && ImGui::IsKeyPressed(ImGuiKey_F11,false);
        if(toggle)ImGui::OpenPopup("Cinematic recorder");
        if(ImGui::BeginPopupModal("Cinematic recorder",nullptr,ImGuiWindowFlags_AlwaysAutoResize)){
            ImGui::TextUnformatted("Silent AVI: 320 x 180, 10 fps, up to 10 seconds, game view only.");
            ImGui::TextUnformatted(s.status);
            if(ImGui::Button(s.recording?"Stop and save":"Start recording")){if(s.recording)stop();else start();}
            ImGui::SameLine();
            if(ImGui::Button("Close"))ImGui::CloseCurrentPopup();
            ImGui::EndPopup();
        }
    }
    if(probe && play && !s.recording)start();
    if(!s.recording)return;
    const auto elapsed=ClipElapsed(s);
    if(!play){stop();return;}
    if(elapsed>=(probe?1500u:10000u)){stop();return;}
    if(!s.timeline.NeedsFrame(elapsed))return;
    CinematicAvi::Frame bytes(CinematicAvi::FrameBytes);
    const auto hr=ReadPlayTarget([&](const std::uint8_t* src,unsigned sw,unsigned sh,std::size_t pitch){
        const auto fit=ScreenshotImage::Contain(sw,sh,CinematicAvi::Width,CinematicAvi::Height);
        if(!src || !fit.width || pitch<std::size_t(sw)*4)return false;
        for(unsigned y=fit.y;y<fit.y+fit.height;++y){
            const auto sy=((2ull*(y-fit.y)+1)*sh)/(2*fit.height);
            auto* row=bytes.data()+(CinematicAvi::Height-1-y)*CinematicAvi::Width*3;
            for(unsigned x=fit.x;x<fit.x+fit.width;++x){
                const auto sx=((2ull*(x-fit.x)+1)*sw)/(2*fit.width);
                const auto* p=src+sy*pitch+sx*4;
                row[x*3]=p[2];row[x*3+1]=p[1];row[x*3+2]=p[0];
            }
        }
        return true;
    });
    if(FAILED(hr) || !s.timeline.Record(std::move(bytes),elapsed)){
        s.recording=false;
        s.timeline={};
        s.status="Recording stopped: the game frame could not be captured.";
        if(probe)PostQuitMessage(85);
    }
}
void Graphics::ShowPlayScreenshot()
{
    if(!m_pRenderTargetBuffer_Game)return;
    if(!m_checkedPlayScreenshot && GetEnvironmentVariableA("VANAHEIM_SESSION23_THIRD_PERSON",nullptr,0) &&
       GetEnvironmentVariableA("VANAHEIM_CINEMATIC_PROBE",nullptr,0) && GetEnvironmentVariableA("GITHUB_ACTIONS",nullptr,0)){
        m_checkedPlayScreenshot=true;
        if(FAILED(WritePlayScreenshot(640,360)))PostQuitMessage(86);
    }
    if(m_smokeCapture) {
        // Opt-in packaged regression, never a capture on ordinary smoke runs.
        if(!m_checkedPlayScreenshot && GetEnvironmentVariableA("VANAHEIM_SCREENSHOT_SMOKE",nullptr,0)) {
            m_checkedPlayScreenshot=true;
            const auto result=WritePlayScreenshot(640,360);
            if(FAILED(result))std::ofstream("smoke-errors.txt",std::ios::app)<<"Clean screenshot export failed\n";
        }
        return;
    }
    if(!ImGui::GetCurrentContext())return;
    static bool nativeSize=true;
    static int width=1920,height=1080;
    static const char* status="";
    auto& io=ImGui::GetIO();
    if(!io.WantTextInput && io.KeyCtrl && io.KeyShift && ImGui::IsKeyPressed(ImGuiKey_F12,false)){
        status="";
        ImGui::OpenPopup("Game screenshot");
    }
    if(ImGui::BeginPopupModal("Game screenshot",nullptr,ImGuiWindowFlags_AlwaysAutoResize)){
        D3D11_TEXTURE2D_DESC desc{};
        m_pRenderTargetBuffer_Game->GetDesc(&desc);
        ImGui::Text("Save the game image only. Editor panels and overlays are not included.");
        ImGui::Checkbox("Use native render size",&nativeSize);
        ImGui::Text("Rendered frame: %u x %u",desc.Width,desc.Height);
        if(!nativeSize) {
            ImGui::InputInt("Width",&width);
            ImGui::InputInt("Height",&height);
            ImGui::Text("Export resizes the rendered frame without stretching it.");
        }
        const unsigned w=nativeSize?desc.Width:static_cast<unsigned>(width);
        const unsigned h=nativeSize?desc.Height:static_cast<unsigned>(height);
        const bool valid=ScreenshotImage::SizeValid(w,h);
        if(!valid)ImGui::Text("Width and height must each be between 1 and 4096.");
        ImGui::BeginDisabled(!valid);
        if(ImGui::Button("Save BMP"))status=SUCCEEDED(WritePlayScreenshot(w,h))?
            "Saved a new BMP in the Screenshots folder.":
            "Could not save. Check the Screenshots folder and available disk space.";
        ImGui::EndDisabled();
        ImGui::SameLine();
        if(ImGui::Button("Close"))ImGui::CloseCurrentPopup();
        if(*status)ImGui::TextUnformatted(status);
        ImGui::EndPopup();
    }
}

HRESULT Graphics::ValidateGameTarget() const
{
    HRESULT hr=CaptureTarget(m_pRenderTargetBuffer_Game,"smoke-scene.bmp");
    if (FAILED(hr)) return hr;
    D3D11_TEXTURE2D_DESC desc{};
    m_pRenderTargetBuffer_Game->GetDesc(&desc);
    desc.Usage = D3D11_USAGE_STAGING;
    desc.BindFlags = 0;
    desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;

    // Sky makes the composite non-black even without geometry, so independently
	// test the HDR target's opaque-pixel coverage before declaring smoke success.
	ID3D11Resource* hdrSource = nullptr;
	m_hdrGame.sample->GetResource(&hdrSource);
	if (!hdrSource) return E_UNEXPECTED;
	desc.Format = DXGI_FORMAT_R16G16B16A16_FLOAT;
	ID3D11Texture2D* hdrStaging = nullptr;
	hr = m_pDevice->CreateTexture2D(&desc, nullptr, &hdrStaging);
	if (SUCCEEDED(hr))
	{
		m_pDeviceContext->CopyResource(hdrStaging, hdrSource);
		D3D11_MAPPED_SUBRESOURCE hdrMapped{};
		hr = m_pDeviceContext->Map(hdrStaging, 0, D3D11_MAP_READ, 0, &hdrMapped);
		if (SUCCEEDED(hr))
		{
			unsigned int geometryPixels = 0;
			for (UINT y = 0; y < desc.Height; ++y)
			{
				const auto* row = reinterpret_cast<const unsigned short*>(static_cast<const unsigned char*>(hdrMapped.pData) + y * hdrMapped.RowPitch);
				for (UINT x = 0; x < desc.Width; ++x)
					if (row[4*x+3] >= 0x3800 && row[4*x+3] < 0x7c00) ++geometryPixels;
			}
			m_pDeviceContext->Unmap(hdrStaging, 0);
			std::ofstream coverage("smoke-geometry.txt");
			coverage << "opaqueHDRPixels=" << geometryPixels << '\n';
			if (geometryPixels < 100 || !coverage.good()) hr = E_FAIL;
		}
		hdrStaging->Release();
	}
	hdrSource->Release();
	return FAILED(hr) ? hr : m_pDevice->GetDeviceRemovedReason();
}

HRESULT Graphics::CreateHdrTarget(UINT width, UINT height, HdrTarget& target, DXGI_FORMAT format)
{
    D3D11_TEXTURE2D_DESC desc{};
    desc.Width = width;
    desc.Height = height;
    desc.MipLevels = desc.ArraySize = 1;
    desc.Format = format;
    desc.SampleDesc.Count = 1;
    desc.Usage = D3D11_USAGE_DEFAULT;
    desc.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
    ID3D11Texture2D* texture = nullptr;
    HRESULT hr = m_pDevice->CreateTexture2D(&desc, nullptr, &texture);
    if (FAILED(hr)) return hr;
    hr = m_pDevice->CreateRenderTargetView(texture, nullptr, &target.render);
    if (SUCCEEDED(hr)) hr = m_pDevice->CreateShaderResourceView(texture, nullptr, &target.sample);
    texture->Release();
    return hr;
}

HRESULT Graphics::ResolveHdr(const HdrTarget& target, ID3D11RenderTargetView* output, const LightingSettings& lighting)
{
    const float exposure = lighting.exposure;
    if (!m_composite || !target.sample || !output || !(exposure >= 0.0f && exposure <= 100.0f)) return E_INVALIDARG;
    auto* source = m_composite->GetVariableByName("gScene")->AsShaderResource();
    auto* scale = m_composite->GetVariableByName("gExposure")->AsScalar();
    auto* horizon = m_composite->GetVariableByName("gSkyHorizon")->AsVector();
    auto* zenith = m_composite->GetVariableByName("gSkyZenith")->AsVector();
    if (!horizon->IsValid() || !zenith->IsValid()) return E_FAIL;
    auto* pass = m_composite->GetTechniqueByName("Composite")->GetPassByIndex(0);
    if (!source->IsValid() || !scale->IsValid() || !pass->IsValid()) return E_FAIL;

    auto* camera = Locator::GetSceneCameraService();
    if (!camera) return E_UNEXPECTED;
    auto inverse = camera->GetViewInverse();
    const auto& projection = camera->GetProjection();
    if (!(projection._11 > 0 && projection._22 > 0)) return E_INVALIDARG;
    float optics[4] = {1.f/projection._11, 1.f/projection._22, lighting.occlusion, lighting.bloom};
    float sunlight[4] = {lighting.direction[0], lighting.direction[1], lighting.direction[2], lighting.intensity};
    float grade[4] = {lighting.saturation, lighting.contrast, lighting.clouds, lighting.antiAlias};
    if (FAILED(m_composite->GetVariableByName("gViewInverse")->AsMatrix()->SetMatrix(&inverse._11)) ||
        FAILED(m_composite->GetVariableByName("gOrthographic")->AsScalar()->SetBool(projection._44==1.f)) ||
        FAILED(m_composite->GetVariableByName("gOptics")->AsVector()->SetFloatVector(optics)) ||
        FAILED(m_composite->GetVariableByName("gSun")->AsVector()->SetFloatVector(sunlight)) ||
        FAILED(m_composite->GetVariableByName("gGrade")->AsVector()->SetFloatVector(grade))) return E_FAIL;

    // Preserve fixed-function state for the next camera's mesh pass.
    ID3D11DepthStencilState* depth = nullptr;
    ID3D11RasterizerState* raster = nullptr;
    ID3D11BlendState* blend = nullptr;
    UINT stencilRef = 0, sampleMask = 0;
    float blendFactor[4]{};
    m_pDeviceContext->OMGetDepthStencilState(&depth, &stencilRef);
    m_pDeviceContext->OMGetBlendState(&blend, blendFactor, &sampleMask);
    m_pDeviceContext->RSGetState(&raster);
    ID3D11ShaderResourceView* empty = nullptr;
    m_pDeviceContext->PSSetShaderResources(0, 1, &empty);
    m_pDeviceContext->OMSetRenderTargets(1, &output, nullptr);
    auto* ids=m_composite->GetVariableByName("gObjectIds")->AsShaderResource();
    const unsigned selected=(&target==&m_hdrGame)?m_selectedId:0;
    HRESULT hr=ids->SetResource(selected?m_idTarget.sample:nullptr);
    if(SUCCEEDED(hr)) hr=m_composite->GetVariableByName("gSelected")->AsScalar()->SetInt(static_cast<int>(selected));
    if(SUCCEEDED(hr)) hr=source->SetResource(target.sample);
    if (SUCCEEDED(hr)) hr = scale->SetFloat(exposure);
    float horizonColor[4] = {lighting.fogColor[0], lighting.fogColor[1], lighting.fogColor[2], 0};
    float zenithColor[4] = {lighting.skyZenith[0], lighting.skyZenith[1], lighting.skyZenith[2], 0};
    if (SUCCEEDED(hr)) hr = horizon->SetFloatVector(horizonColor);
    if (SUCCEEDED(hr)) hr = zenith->SetFloatVector(zenithColor);
    if (SUCCEEDED(hr)) hr = pass->Apply(0, m_pDeviceContext);
    if (SUCCEEDED(hr))
    {
        m_pDeviceContext->IASetInputLayout(nullptr);
        m_pDeviceContext->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        m_pDeviceContext->Draw(3, 0);
    }
    source->SetResource(nullptr);
    ids->SetResource(nullptr);
    ID3D11ShaderResourceView* cleared[2]{};
    m_pDeviceContext->PSSetShaderResources(0,2,cleared);
    m_pDeviceContext->OMSetDepthStencilState(depth, stencilRef);
    m_pDeviceContext->OMSetBlendState(blend, blendFactor, sampleMask);
    m_pDeviceContext->RSSetState(raster);
    DELETE_RESOURCE(depth);
    DELETE_RESOURCE(blend);
    DELETE_RESOURCE(raster);
    return hr;
}
bool Graphics::ResolveGame(const LightingSettings& lighting)
{
    m_collectIds=false;
    const HRESULT hr = ResolveHdr(m_hdrGame, m_pRenderTargetView_Game, lighting);
    LOG_HRESULT(hr, "Graphics::ResolveHdr", __FILE__, std::to_string(__LINE__));
    return SUCCEEDED(hr);
}
bool Graphics::ResolveCamera(const LightingSettings& lighting)
{
    const HRESULT hr = ResolveHdr(m_hdrCamera, m_pRenderTargetView_Camera, lighting);
    LOG_HRESULT(hr, "Graphics::ResolveHdr", __FILE__, std::to_string(__LINE__));
    return SUCCEEDED(hr);
}

// Delayed query ring: never waits or flushes for timing results.
void Graphics::InitializeGpuTimers()
{
    D3D11_QUERY_DESC query{};
    for (auto& slot : m_gpuTimers)
    {
        query.Query = D3D11_QUERY_TIMESTAMP_DISJOINT;
        HRESULT hr = m_pDevice->CreateQuery(&query, &slot.disjoint);
        query.Query = D3D11_QUERY_TIMESTAMP;
        if (SUCCEEDED(hr)) hr = m_pDevice->CreateQuery(&query, &slot.begin);
        if (SUCCEEDED(hr)) hr = m_pDevice->CreateQuery(&query, &slot.end);
        if (FAILED(hr))
        {
            DELETE_RESOURCE(slot.disjoint);
            DELETE_RESOURCE(slot.begin);
            DELETE_RESOURCE(slot.end);
        }
    }
}
void Graphics::BeginGpuTimer()
{
    m_activeGpuTimer = -1;
    for (int i = 0; i < 3; ++i)
    {
        auto& slot = m_gpuTimers[i];
        if (!slot.disjoint || !slot.pending) continue;
        D3D11_QUERY_DATA_TIMESTAMP_DISJOINT timing{};
        UINT64 start = 0, end = 0;
        const UINT flags = D3D11_ASYNC_GETDATA_DONOTFLUSH;
        const HRESULT hr = m_pDeviceContext->GetData(slot.disjoint, &timing, sizeof(timing), flags);
        if (hr == S_FALSE) continue;
        if (FAILED(hr)) { slot.pending = false; continue; }
        if (m_pDeviceContext->GetData(slot.begin, &start, sizeof(start), flags) != S_OK ||
            m_pDeviceContext->GetData(slot.end, &end, sizeof(end), flags) != S_OK) continue;
        if (!timing.Disjoint && timing.Frequency && end >= start){
            const double ms=1000.0*static_cast<double>(end-start)/static_cast<double>(timing.Frequency);
            profiler.history.ResolveGpu(slot.frame,ms);
            m_gpuMilliseconds=static_cast<float>(ms);
        }
        slot.pending = false;
    }
    for (int i = 0; i < 3; ++i)
    {
        auto& slot = m_gpuTimers[i];
        if (!slot.disjoint || slot.pending) continue;
        slot.frame=profiler.history.NextId();
        m_pDeviceContext->Begin(slot.disjoint);
        m_pDeviceContext->End(slot.begin);
        m_activeGpuTimer = i;
        break;
    }
}
void Graphics::EndGpuTimer()
{
    if (m_activeGpuTimer < 0) return;
    auto& slot = m_gpuTimers[m_activeGpuTimer];
    m_pDeviceContext->End(slot.end);
    m_pDeviceContext->End(slot.disjoint);
    slot.pending = true;
    m_activeGpuTimer = -1;
}
