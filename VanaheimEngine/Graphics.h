#pragma once

class Graphics final
{
	public:
		Graphics(HWND hWnd, const int width, const int height);
		Graphics(Window* pWindow);
		~Graphics();

		Graphics(const Graphics&) = delete;
		Graphics& operator=(const Graphics&) = delete;
		Graphics(Graphics&&) = delete;
		Graphics& operator=(Graphics&&) = delete;

		// Build a directional-light camera around a caller-supplied scene region.
		static HRESULT BuildShadowProjection(const DirectX::XMFLOAT3& center, const DirectX::XMFLOAT3& towardLight, float radius, DirectX::XMFLOAT4X4& result)
		{
			using namespace DirectX;
			if (!(radius > 0.01f && radius < 1000000.0f)) return E_INVALIDARG;
			XMVECTOR direction = XMLoadFloat3(&towardLight);
			float lengthSquared = XMVectorGetX(XMVector3LengthSq(direction));
			if (!(lengthSquared > 1e-8f && lengthSquared < 1e20f)) return E_INVALIDARG;
			direction = XMVector3Normalize(direction);
			XMVECTOR target = XMLoadFloat3(&center);
			XMVECTOR eye = XMVectorAdd(target, XMVectorScale(direction, radius * 2.0f));
			XMVECTOR up = XMVectorSet(0,1,0,0);
			if (XMVectorGetX(XMVector3Dot(direction, up)) > 0.99f ||
				XMVectorGetX(XMVector3Dot(direction, up)) < -0.99f)
				up = XMVectorSet(0,0,1,0);
			XMMATRIX view = XMMatrixLookAtLH(eye, target, up);
			XMMATRIX projection = XMMatrixOrthographicLH(radius*2.0f, radius*2.0f, radius*0.5f, radius*3.5f);
			XMStoreFloat4x4(&result, XMMatrixMultiply(view, projection));
			return S_OK;
		}

		// Caller owns returned views. Both refer to the same depth texture.
		HRESULT CreateShadowDepthResources(UINT resolution, ID3D11DepthStencilView** depth, ID3D11ShaderResourceView** shaderView)
		{
			if (!depth || !shaderView) return E_POINTER;
			*depth = nullptr;
			*shaderView = nullptr;
			if (!m_pDevice || resolution == 0 || resolution > 16384) return E_INVALIDARG;
			D3D11_TEXTURE2D_DESC desc{};
			desc.Width = desc.Height = resolution;
			desc.MipLevels = desc.ArraySize = 1;
			desc.Format = DXGI_FORMAT_R32_TYPELESS;
			desc.SampleDesc.Count = 1;
			desc.Usage = D3D11_USAGE_DEFAULT;
			desc.BindFlags = D3D11_BIND_DEPTH_STENCIL | D3D11_BIND_SHADER_RESOURCE;
			ID3D11Texture2D* texture = nullptr;
			HRESULT hr = m_pDevice->CreateTexture2D(&desc, nullptr, &texture);
			if (FAILED(hr)) return hr;
			D3D11_DEPTH_STENCIL_VIEW_DESC dsv{};
			dsv.Format = DXGI_FORMAT_D32_FLOAT;
			dsv.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;
			hr = m_pDevice->CreateDepthStencilView(texture, &dsv, depth);
			if (SUCCEEDED(hr))
			{
				D3D11_SHADER_RESOURCE_VIEW_DESC srv{};
				srv.Format = DXGI_FORMAT_R32_FLOAT;
				srv.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
				srv.Texture2D.MipLevels = 1;
				hr = m_pDevice->CreateShaderResourceView(texture, &srv, shaderView);
			}
			texture->Release();
			if (FAILED(hr) && *depth) { (*depth)->Release(); *depth = nullptr; }
			return hr;
		}

		void ClearBackbuffer();
		void PresentBackbuffer();

		inline ID3D11Device* GetDevice() const { return m_pDevice; }
		inline ID3D11DeviceContext* GetDeviceContext() const { return m_pDeviceContext; }
		inline IDXGISwapChain* GetSwapChain() const { return m_pSwapChain; }
		inline ID3D11ShaderResourceView* GetShaderResourceView_Game() const { return m_pShaderResourceView_Game; }
		inline ID3D11ShaderResourceView* GetShaderResourceView_Camera() const { return m_pShaderResourceView_Camera; }
		
		void SetMainRenderTarget();
		void SetGameRenderTarget();
		void SetCameraRenderTarget();

		void SetFullscreen(const bool isFullscreen)
		{
			m_pSwapChain->SetFullscreenState(isFullscreen, NULL);
		}
		bool GetIsFullscreen() const
		{
			BOOL isFullScreen{};
			m_pSwapChain->GetFullscreenState(&isFullScreen, NULL);
			return (bool)isFullScreen;
		}

	protected:
	private:
		HWND m_Window;

		ID3D11Device* m_pDevice;
		ID3D11DeviceContext* m_pDeviceContext;
		IDXGIFactory* m_pDXGIFactory;
		IDXGISwapChain* m_pSwapChain;

		ID3D11Resource* m_pRenderTargetBuffer_Main;
		ID3D11RenderTargetView* m_pRenderTargetView_Main;
		
		ID3D11Texture2D* m_pDepthStencilBufferGame;
		ID3D11DepthStencilView* m_pDepthStencilViewGame;
		ID3D11Texture2D* m_pRenderTargetBuffer_Game;
		ID3D11RenderTargetView* m_pRenderTargetView_Game;
		ID3D11ShaderResourceView* m_pShaderResourceView_Game;

		ID3D11Texture2D* m_pDepthStencilBufferCamera;
		ID3D11DepthStencilView* m_pDepthStencilViewCamera;
		ID3D11Texture2D* m_pRenderTargetBuffer_Camera;
		ID3D11RenderTargetView* m_pRenderTargetView_Camera;
		ID3D11ShaderResourceView* m_pShaderResourceView_Camera;

		HRESULT InitializeDirectX(const int width, const int height);
		HRESULT CreateDevice_Context();
		HRESULT CreateFactory();
		HRESULT CreateSwapChain(const int width, const int height);
		HRESULT CreateDepth_Stencil_Resources(const int width, const int height);
		HRESULT CreateDepth_Stencil_Resources2(const int width, const int height);
		HRESULT CreateRenderTarget_Main();
		HRESULT CreateRenderTarget_Game(const int width, const int height);
		HRESULT CreateRenderTarget_Camera(const int width, const int height);
		HRESULT CreateShaderResourceView_Game();
		HRESULT CreateShaderResourceView_Camera();
};