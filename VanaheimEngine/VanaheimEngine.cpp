// >----------------------------------< //
// > Copyright 2022 - Vanaheim Engine < //
// > Author: Steve Verhoeven		  < //
// >----------------------------------< //
#include "VanaheimPCH.h"
#include "VanaheimEngine.h"

// Vanaheim includes
#include "Timer.h"
#include "Window.h"
#include "Graphics.h"
#include "Application.h"
#include "Scene.h"

VanaheimEngine::VanaheimEngine()
			   : m_pTimer(nullptr)
			   , m_pWindow(nullptr)
			   , m_pGraphics(nullptr)
			   , m_pUIManager(nullptr)
			   , m_pDebugLogger(nullptr)
			   , m_pSceneManager(nullptr)
			   , m_pInputManager(nullptr)
			   , m_pResourceManager(nullptr)
			   , m_pGeneratorManager(nullptr)
{}
VanaheimEngine::~VanaheimEngine()
{
	DELETE_POINTER(m_pSceneManager);
	DELETE_POINTER(m_pGeneratorManager);
	DELETE_POINTER(m_pResourceManager);
	DELETE_POINTER(m_pInputManager);
	DELETE_POINTER(m_pGraphics);
	DELETE_POINTER(m_pWindow);
	DELETE_POINTER(m_pTimer);
	DELETE_POINTER(m_pDebugLogger);
	Locator::ProvideSceneService(nullptr);
	Locator::ProvideRenderCameraService(nullptr);
	Locator::ProvideGeneratorManagerService(nullptr);
	Locator::ProvideResourceService(nullptr);
	Locator::ProvideInputService(nullptr);
	Locator::ProvideGraphicsService(nullptr);
	Locator::ProvideWindowService(nullptr);
	Locator::ProvideTimerService(nullptr);
	Locator::ProvideLoggingService(nullptr);
	Locator::ProvideEditorService(nullptr);
}

bool VanaheimEngine::Initialize(HINSTANCE instance)
{
	m_pDebugLogger = new DebugLogger();
	m_pDebugLogger->Initialize();
	Locator::ProvideLoggingService(m_pDebugLogger);	
	m_pWindow = new Window("Vanaheim Engine", instance);
	if (!m_pWindow->GetWindowHandle()) return false;
	m_pGraphics = new Graphics(m_pWindow);
	if (!m_pGraphics->IsReady()) return false;

	InitializeLocator();
	InitializeEngineUI();
	return true;
}
int VanaheimEngine::EngineLoop(Application& vEditor)
{
	const float timeEachUpdate{ m_pTimer->GetMsEachUpdate() };

	const bool smoke = GetEnvironmentVariableA("VANAHEIM_SMOKE", nullptr, 0) != 0;
	unsigned int frames = 0;
	MSG msg{};
	while (msg.message != WM_QUIT)
	{
		// Update engine
		m_pTimer->Update();

		const float elapsedSec{ m_pTimer->GetElapsedTime() };

		// Update input
		msg = m_pInputManager->ProcessInput(elapsedSec);

		if (msg.message == WM_QUIT)
			break;

		// Update game
		while (m_pTimer->GetLag() >= timeEachUpdate)
		{
			vEditor.FixedUpdate();
			m_pSceneManager->FixedUpdate(timeEachUpdate);
			m_pTimer->SubtractFixedUpdateFromLag();
		}
		vEditor.Update();
		m_pSceneManager->Update(elapsedSec);
		m_pSceneManager->LateUpdate();

		// Render game
		if (!m_pSceneManager->Render(vEditor, *m_pGraphics))
        {
            m_pInputManager->QuitGame();
            return 4;
        }
		if (smoke && ++frames == 12)
		{
			const auto* scene = m_pSceneManager->GetActiveGameScene();
			const HRESULT hr = m_pGraphics->ValidateGameTarget();
			std::ofstream report("smoke-result.txt");
			report << "frames=" << frames << "\nreadback=" << std::hex << hr
				<< "\nshadow=" << (scene ? scene->GetShadowStatus() : E_FAIL)
				<< "\nshadowDraws=" << std::dec << (scene ? scene->GetShadowDraws() : 0)
				<< "\nindexedDraws=" << m_pGraphics->GetDrawCalls()
				<< "\nsubmittedIndices=" << m_pGraphics->GetSubmittedIndices()
				<< "\npresent=" << std::hex << m_pGraphics->GetLastPresentStatus() << '\n';
			m_pInputManager->QuitGame();
			return scene && scene->GetShadowStatus() == S_OK && scene->GetShadowDraws() > 0 && m_pGraphics->GetDrawCalls() > scene->GetShadowDraws() && SUCCEEDED(hr) && SUCCEEDED(m_pGraphics->GetLastPresentStatus()) && report.good() ? 0 : 3;
		}
	}

	return smoke ? 4 : static_cast<int>(msg.wParam);
}

void VanaheimEngine::InitializeLocator()
{
	Locator::ProvideGraphicsService(m_pGraphics);
	Locator::ProvideWindowService(m_pWindow);
	
	//m_pUIManager = new UIManager(m_pWindow);
	//Locator::ProvideUIManagerService(m_pUIManager);

	m_pTimer = new Timer();
	Locator::ProvideTimerService(m_pTimer);

	m_pSceneManager = new SceneManager();
	Locator::ProvideSceneService(m_pSceneManager);

	m_pInputManager = new InputManager();
	Locator::ProvideInputService(m_pInputManager);

	m_pResourceManager = new ResourceManager();
	Locator::ProvideResourceService(m_pResourceManager);

	m_pGeneratorManager = new GeneratorManager();
	Locator::ProvideGeneratorManagerService(m_pGeneratorManager);
}
void VanaheimEngine::InitializeEngineUI()
{
	/*InspectorUI* pInspectorUI{ new InspectorUI() };
	m_pUIManager->AddUI(pInspectorUI);

	ConsoleUI* pConsoleUI{ new ConsoleUI() };
	m_pUIManager->AddUI(pConsoleUI);

	ViewportUI* pViewportUI{ new ViewportUI() };
	m_pUIManager->AddUI(pViewportUI);

	HierarchyUI* pHierarchyUI{ new HierarchyUI() };
	m_pUIManager->AddUI(pHierarchyUI);

	CameraViewportUI* pCameraViewportUI{ new CameraViewportUI() };
	m_pUIManager->AddUI(pCameraViewportUI);*/
}

void VanaheimEngine::Render()
{
	/*m_pGraphics->ClearBackbuffer();
	Locator::GetSceneManagerService()->Render(null, NULL);
	m_pGraphics->PresentBackbuffer();*/
}