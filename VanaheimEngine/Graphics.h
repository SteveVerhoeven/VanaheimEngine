#pragma once
#include "LightingSettings.h"
#include "Dx11Provenance.h"
#include <vector>
#include <memory>
class GameObject;

#include "FrameBackend.h"

class Graphics final : public FrameBackend
{
	public:
		Graphics(HWND hWnd, const int width, const int height);
		Graphics(Window* pWindow);
		~Graphics() override;

		Graphics(const Graphics&) = delete;
		Graphics& operator=(const Graphics&) = delete;
		Graphics(Graphics&&) = delete;
		Graphics& operator=(Graphics&&) = delete;

		// Scoped depth pass restores output targets and viewport state on exit.
		class ShadowPass final
		{
		public:
			ShadowPass(ID3D11DeviceContext* context, ID3D11DepthStencilView* depth, UINT resolution)
			{
				if (!context || !depth || !resolution || resolution > 16384) return;
				m_context = context;
				m_context->AddRef();
				m_context->OMGetRenderTargets(D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT, m_targets, &m_depth);
				m_context->RSGetViewports(&m_viewportCount, m_viewports);
				m_context->OMGetDepthStencilState(&m_depthState, &m_stencilRef);
				// Unbind pixel shader resources before writing to the shadow texture.
				ID3D11ShaderResourceView* empty[D3D11_COMMONSHADER_INPUT_RESOURCE_SLOT_COUNT]{};
				m_context->PSSetShaderResources(0, D3D11_COMMONSHADER_INPUT_RESOURCE_SLOT_COUNT, empty);
				m_context->OMSetRenderTargets(0, nullptr, depth);
				D3D11_VIEWPORT viewport{};
				viewport.Width = viewport.Height = static_cast<float>(resolution);
				viewport.MaxDepth = 1.0f;
				m_context->RSSetViewports(1, &viewport);
				m_context->ClearDepthStencilView(depth, D3D11_CLEAR_DEPTH, 1.0f, 0);
			}
			~ShadowPass()
			{
				if (!m_context) return;
				m_context->OMSetRenderTargets(D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT, m_targets, m_depth);
				m_context->RSSetViewports(m_viewportCount, m_viewports);
				m_context->OMSetDepthStencilState(m_depthState, m_stencilRef);
				if (m_depthState) m_depthState->Release();
				for (auto* target : m_targets) if (target) target->Release();
				if (m_depth) m_depth->Release();
				m_context->Release();
			}
			ShadowPass(const ShadowPass&) = delete;
			ShadowPass& operator=(const ShadowPass&) = delete;
			bool IsActive() const { return m_context != nullptr; }
		private:
			ID3D11DeviceContext* m_context = nullptr;
			ID3D11RenderTargetView* m_targets[D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT]{};
			ID3D11DepthStencilView* m_depth = nullptr;
			ID3D11DepthStencilState* m_depthState = nullptr;
			UINT m_stencilRef = 0;
			UINT m_viewportCount = D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE;
			D3D11_VIEWPORT m_viewports[D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE]{};
		};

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

		bool IsReady() const { return SUCCEEDED(m_initializeStatus); }
		HRESULT ValidateGameTarget() const;
		void RecordDraw(UINT indexCount, UINT instances = 1) { ++m_drawCalls; m_submittedIndices += static_cast<unsigned long long>(indexCount) * instances; }
		unsigned int GetDrawCalls() const { return m_drawCalls; }
		unsigned long long GetSubmittedIndices() const { return m_submittedIndices; }
		HRESULT GetLastPresentStatus() const { return m_presentStatus; }
		float GetGpuMilliseconds() const { return m_gpuMilliseconds; }
		bool ResolveGame(const LightingSettings& lighting) override;
		bool ResolveCamera(const LightingSettings& lighting) override;
		void ClearBackbuffer() override;
		void PresentBackbuffer() override;

		inline ID3D11Device* GetDevice() const { return m_pDevice; }
        Dx11Provenance::Request InitialDx11Request() const { return m_initialDx11Request; }
        bool Dx11FallbackAttempted() const { return m_dx11Fallback; }
        bool Dx11DeviceCreated() const { return m_dx11Created; }
		inline ID3D11DeviceContext* GetDeviceContext() const { return m_pDeviceContext; }
		inline IDXGISwapChain* GetSwapChain() const { return m_pSwapChain; }
		inline ID3D11ShaderResourceView* GetShaderResourceView_Game() const { return m_pShaderResourceView_Game; }
		inline ID3D11ShaderResourceView* GetShaderResourceView_Camera() const { return m_pShaderResourceView_Camera; }
		
		void SetMainRenderTarget() override;
		void SetGameRenderTarget() override;
        ID3D11RasterizerState* WireState() const { return m_collectIds && editorView==6 && !gameView?m_wire:nullptr; }
        int editorView=0;
        bool gameView=false;
        void SetSelection(const std::vector<GameObject*>& objects) { m_selectedObjects=objects; }
        std::vector<GameObject*> PickRect(float left,float top,float right,float bottom);
        unsigned RegisterVisible(GameObject* object);
        GameObject* Pick(float u,float v);
        HRESULT CaptureSmokeFrame(const char* path) const {
            return m_smokeCapture?CaptureTarget(m_pRenderTargetBuffer_Main,path):E_ACCESSDENIED;
        }
        HRESULT CaptureProfile(unsigned frame) const {
            if(!m_smokeCapture || frame<12 || frame>15)return E_INVALIDARG;
            const char* names[]={"smoke-v096-profile-12.bmp","smoke-v096-profile-13.bmp",
                                 "smoke-v096-profile-14.bmp","smoke-v096-profile-15.bmp"};
            return CaptureTarget(m_pRenderTargetBuffer_Main,names[frame-12]);
        }
        HRESULT CaptureWire() const { return CaptureTarget(m_pRenderTargetBuffer_Game,"smoke-wire.bmp"); }
        HRESULT CaptureNormals() const { return CaptureTarget(m_pRenderTargetBuffer_Game,"smoke-normals.bmp"); }
        HRESULT CapturePlay() const { return CaptureTarget(m_pRenderTargetBuffer_Game,"smoke-play.bmp"); }
        HRESULT CaptureSelection() const { return CaptureTarget(m_pRenderTargetBuffer_Game,"smoke-selection.bmp"); }
		void SetCameraRenderTarget() override;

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
		struct GpuTimerSlot
		{
			ID3D11Query* disjoint = nullptr;
			ID3D11Query* begin = nullptr;
			ID3D11Query* end = nullptr;
            Profiling::Id frame = 0;
			bool pending = false;
		};
		GpuTimerSlot m_gpuTimers[3]{};
		int m_activeGpuTimer = -1;
		float m_gpuMilliseconds = -1.0f;
		void InitializeGpuTimers();
		void BeginGpuTimer();
		void EndGpuTimer();
		HRESULT m_initializeStatus = E_FAIL;
		HRESULT m_presentStatus = S_FALSE;
		unsigned int m_drawCalls = 0;
		unsigned long long m_submittedIndices = 0;
		HWND m_Window;

        Dx11Provenance::Request m_initialDx11Request = Dx11Provenance::Request::Hardware;
        bool m_dx11Fallback = false;
        bool m_dx11Created = false;
		ID3D11Device* m_pDevice;
		ID3D11DeviceContext* m_pDeviceContext;
		IDXGIFactory* m_pDXGIFactory;
		IDXGISwapChain* m_pSwapChain;

		ID3D11Texture2D* m_pRenderTargetBuffer_Main;
        HRESULT CaptureTarget(ID3D11Texture2D* target, const char* path) const;
        bool m_smokeCapture = false;
        unsigned int m_smokeFrame = 0;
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

		struct HdrTarget
		{
			ID3D11RenderTargetView* render = nullptr;
			ID3D11ShaderResourceView* sample = nullptr;
		};
		HdrTarget m_hdrGame{}, m_hdrCamera{}, m_idTarget{};
        ID3D11RasterizerState* m_wire=nullptr;
        ID3D11Texture2D* m_idPixel=nullptr;
        struct VisibleObject { GameObject* object; std::weak_ptr<int> life; };
        std::vector<VisibleObject> m_visible;
        std::vector<GameObject*> m_selectedObjects;
        unsigned m_selectedId=0;
        bool m_collectIds=false;
        UINT m_idWidth=0,m_idHeight=0;
		ID3DX11Effect* m_composite = nullptr;
		HRESULT CreateHdrTarget(UINT width, UINT height, HdrTarget& target, DXGI_FORMAT format=DXGI_FORMAT_R16G16B16A16_FLOAT);
		HRESULT ResolveHdr(const HdrTarget& target, ID3D11RenderTargetView* output, const LightingSettings& lighting);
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