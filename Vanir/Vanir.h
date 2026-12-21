#pragma once
#include <Application.h>
#include <memory>
#include <functional>
class PlaySession;
class LiveProperties;

// Editor for VanaheimEngine
class Vanir final : public Application
{
	public:
		Vanir(const std::string& name);
		virtual ~Vanir();

		Vanir(const Vanir& other) = delete;
		Vanir(Vanir&& other) = delete;
		Vanir& operator=(const Vanir& other) = delete;
		Vanir& operator=(Vanir&& other) = delete;

		void Initialize() override;
		void PostInitialize() override;
		
		void RequestPlay(){m_startPlay=true;}
        void RequestMission(){m_mission=true;RequestPlay();}
        void Update() override;
		void FixedUpdate() override;

		void Prerender() override;
		bool PreSideCamRender() override;
		void Render() override;
		void Postrender() override;

		void AddUI(UI* pUI) { m_pUIs.push_back(pUI); }
		template <class T>
		T* GetUI() const;

		void SetFullscreen(const bool isFullscreen) { m_EngineFullScreen = isFullscreen; };
		bool GetFullscreen() const { return m_EngineFullScreen; };

	protected:

	private:
		std::unique_ptr<PlaySession> m_play;
        std::unique_ptr<LiveProperties> m_live;
        bool m_startPlay=false,m_stopPlay=false,m_mission=false,m_replay=false;
        void StopPlay();
        bool CloseDocument(const std::function<bool()>& confirm);
        void TestPlay();
        bool m_showProfiler=false;
        const char* m_profileNotice=nullptr;
        bool m_focusViewport = false;
        bool m_layoutLoaded=false;
        void SyncPanels(bool restore);
        bool m_EngineFullScreen;
		TitlebarUI* m_pTitlebarUI;
		MenubarUI* m_pMenubarUI;
		Window* m_pWindow;
		ImGuiViewport* m_pMainViewport;
		std::vector<UI*> m_pUIs;

		void InitializeImGui(Window* pWindow, Graphics* pGraphics);
		void InitializeUIs();
		void ShutdownImGui();

		// Docking
		void OpenDockSpace();
		void InitDockSpace(const bool drawCustomTitleBar);

		void CloseDockSpace();

		//Style
		void SetThemeColors();
};

template<class T>
inline T* Vanir::GetUI() const
{
	for (UI* pUI : m_pUIs)
	{
		T* pTUI = dynamic_cast<T*>(pUI);
		if (pTUI)
			return pTUI;
	}

	return nullptr;
}