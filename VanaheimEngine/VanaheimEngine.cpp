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
#include "SceneSerializer.h"
#include "Material_Basic.h"
#include "ModelComponent.h"
#include "RenderComponent.h"
#include <fstream>
#include <iterator>
#include "OBJParser.h"
#include <array>
#include <cstring>

namespace
{
    bool CheckLightingSnapshots()
    {
        // RestoreSnapshot replaces the active resource pool on success. Keep
        // these empty-scene tests isolated from the editor's live yard meshes.
        struct FixtureResources
        {
            ResourceManager* original=Locator::GetResourceManagerService();
            ResourceManager pool;
            FixtureResources() { Locator::ProvideResourceService(&pool); }
            ~FixtureResources() { Locator::ProvideResourceService(original); }
        } isolated;
        Scene source, restored;
        SceneSerializer serializer;
        LightingSettings settings;
        settings.skyFill=.625f;
        settings.shadowSoftness=1.5f;
        settings.shadowBias=.002f;
        source.SetLighting(settings);
        auto legacy=serializer.Snapshot(source);
        if (!serializer.RestoreSnapshot(legacy,restored)) return false;
        const auto& result=restored.GetLighting();
        if (result.skyFill!=settings.skyFill || result.shadowSoftness!=settings.shadowSoftness ||
            result.shadowBias!=settings.shadowBias) return false;
        for (const char* key : {"skyFill:", "shadowSoftness:", "shadowBias:"})
        {
            const auto pos=legacy.find(key);
            const auto end=legacy.find('\n',pos);
            if (pos==std::string::npos || end==std::string::npos) return false;
            auto invalid=legacy;
            invalid.replace(pos,end-pos,std::string(key)+" 3.5");
            if (serializer.RestoreSnapshot(invalid,restored) || result.skyFill!=settings.skyFill) return false;
            legacy.erase(pos,end-pos);
        }
        const LightingSettings defaults;
        return serializer.RestoreSnapshot(legacy,restored) && result.skyFill==defaults.skyFill &&
            result.shadowSoftness==defaults.shadowSoftness && result.shadowBias==defaults.shadowBias;
    }

    // Fixture uses the original Win32 .vemeta3 layout independently of size_t.
    bool CheckMeshCacheLayout()
    {
        constexpr char cache[] = "smoke-compat.obj.vemeta3";
        std::array<unsigned char, 100> expected{};
        expected[0] = 1; // 1 vertex, 88 bytes
        expected[92] = 1; // 1 index, value 0
        constexpr float position = 1.25f;
        std::memcpy(expected.data() + 4, &position, sizeof(position));
        {
            std::ofstream out(cache, std::ios::binary);
            if (!out.write(reinterpret_cast<const char*>(expected.data()), sizeof(expected))) return false;
        }
        OBJParser parser;
        std::vector<Vertex_Input> vertices;
        std::vector<uint32_t> indices;
        parser.LoadOBJModel("smoke-compat.obj", vertices, indices);
        if (vertices.size() != 1 || vertices.front().Position.x != position ||
            indices.size() != 1 || indices.front() != 0) return false;
        constexpr char saved[] = "smoke-written.obj.vemeta3";

        parser.ConvertToBinFormat(saved, vertices, indices);
        std::array<unsigned char, 100> actual{};
        std::ifstream in(saved, std::ios::binary);
        return in.read(reinterpret_cast<char*>(actual.data()), sizeof(actual)) &&
            in.peek() == std::char_traits<char>::eof() && actual == expected;
    }
}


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
int VanaheimEngine::EngineLoop(Application& vEditor, unsigned runtimeSmokeFrames)
{
	const float timeEachUpdate{ m_pTimer->GetMsEachUpdate() };

	const bool smoke = GetEnvironmentVariableA("VANAHEIM_SMOKE", nullptr, 0) != 0;
    if (smoke && !runtimeSmokeFrames)
    {
        const auto window = m_pWindow->GetWindowHandle();
        const bool pointerOK = GetWindowLongPtrW(window, GWLP_USERDATA) == reinterpret_cast<LONG_PTR>(m_pWindow);
        const bool cacheOK = CheckMeshCacheLayout();
        std::ofstream trace("smoke-architecture.txt");
        trace << "pointerBytes=" << sizeof(void*) << "\nwindowPointer=" << pointerOK
              << "\nwin32MeshCache=" << cacheOK << '\n';
        if (!pointerOK || !cacheOK || !trace) return 20;
    }
	unsigned int frames = 0;
    DirectX::XMFLOAT3 originalEye{};
    DirectX::XMFLOAT4 originalAngles{};
    LightingSettings baselineLights;
    std::vector<std::pair<Material_Basic*,float>> opacityBackup;
	MSG msg{};
	while (msg.message != WM_QUIT)
	{
        auto& profile=m_pGraphics->profiler;
        profile.Begin();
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
            ++profile.current.fixedSteps;
			vEditor.FixedUpdate();
			m_pSceneManager->FixedUpdate(timeEachUpdate);
			m_pTimer->SubtractFixedUpdateFromLag();
		}
		vEditor.Update();
		m_pSceneManager->Update(elapsedSec);
		m_pSceneManager->LateUpdate();

		// Render game
        profile.Render();
		if (!m_pSceneManager->Render(vEditor, *m_pGraphics))
        {
            m_pInputManager->QuitGame();
            return 4;
        }
        profile.Finish();
        if (smoke) ++frames;
        // Game hosts can opt into a bounded run without editor fixtures.
        if(smoke && runtimeSmokeFrames){
            if(!m_pSceneManager->Playing() || !profile.history.Latest().playing ||
               !m_pGraphics->GetDrawCalls() || FAILED(m_pGraphics->GetLastPresentStatus()))return 27;
            if(frames>=runtimeSmokeFrames)
                return SUCCEEDED(m_pGraphics->CapturePlay()) && profile.history.Save("smoke-runtime-profile.txt")?0:28;
            continue;
        }
        // Direct Play launch checks use a separate process and skip editor fixtures.
        if(smoke && frames==2 && GetEnvironmentVariableA("VANAHEIM_SMOKE_PLAY",nullptr,0)){
            const bool valid=m_pSceneManager->Playing() && m_pGraphics->GetDrawCalls()>0 &&
                SUCCEEDED(m_pGraphics->GetLastPresentStatus()) && SUCCEEDED(m_pGraphics->CapturePlay());
            m_pInputManager->QuitGame();
            return valid?0:21;
        }
        if (smoke && frames >= 2 && frames <= 4)
        {
            auto* active = m_pSceneManager->GetActiveGameScene();
            if (!active) return 11;
            auto settings = active->GetLighting();
            if (frames == 2)
            {
                baselineLights = settings;
                settings.skyFill = 0;
                settings.environment = 0;
                active->SetLighting(settings);
            }
            else if (frames == 3)
            {
                if (FAILED(m_pGraphics->ValidateGameTarget()) ||
                    !MoveFileExA("smoke-scene.bmp","smoke-no-probe.bmp",MOVEFILE_REPLACE_EXISTING)) return 12;
                settings.environment = baselineLights.environment;
                settings.skyFill = baselineLights.skyFill;
                active->SetLighting(settings);
                for (auto* object : active->GetObjects())
                {
                    auto* model = object->GetComponent<ModelComponent>();
                    auto* surface = model ? dynamic_cast<Material_Basic*>(model->GetMaterial()) : nullptr;
                    if (!surface) continue;
                    opacityBackup.emplace_back(surface,surface->GetSurface().opacity);
                }
                for (const auto& entry : opacityBackup)
                    if (FAILED(entry.first->SetOpacity(.5f))) return 13;
            }
            else
            {
                if (FAILED(m_pGraphics->ValidateGameTarget()) ||
                    !MoveFileExA("smoke-scene.bmp","smoke-coverage.bmp",MOVEFILE_REPLACE_EXISTING)) return 14;
                for (const auto& entry : opacityBackup)
                    if (FAILED(entry.first->SetOpacity(entry.second))) return 15;
                opacityBackup.clear();
            }
        }
        if (smoke && frames == 5)
        {
            auto* active=m_pSceneManager->GetActiveGameScene();
            std::ofstream trace("smoke-roundtrip.txt");
            if (!active || active->GetObjects().empty() || FAILED(m_pGraphics->ValidateGameTarget())) return 5;
            if (!MoveFileExA("smoke-scene.bmp","smoke-before.bmp",MOVEFILE_REPLACE_EXISTING)) return 6;
            auto readFrame = [](const char* path)
            {
                std::ifstream file(path,std::ios::binary);
                return std::vector<char>(std::istreambuf_iterator<char>(file),std::istreambuf_iterator<char>());
            };
            const auto baseline = readFrame("smoke-before.bmp");
            for (auto path : {"smoke-no-probe.bmp","smoke-coverage.bmp"})
            {
                const auto variant = readFrame(path);
                if (baseline.size()!=variant.size() || baseline==variant) return 16;
                trace << path << " differs from baseline" << std::endl;
            }
            if (!CheckLightingSnapshots()) return 22;
            trace << "lighting snapshots, legacy defaults and invalid values passed" << std::endl;
            const auto objects=active->GetObjects().size();
            const auto first=active->GetObjects().front();
            const auto lighting=active->GetLighting();
            SceneSerializer serializer;
            trace << "initialObjects=" << objects << std::endl;
            // Save a disabled child and an enabled parent, then restore the child after
            // verification so the final frame can still be compared with the baseline.
            auto* barrier=active->GetObjectByName("Barrier 1");
            if(!barrier || !barrier->GetComponent<RenderComponent>()->GetCanRenderComponent())return 18;
            barrier->GetComponent<RenderComponent>()->SetCanRenderComponent(false);
            if (!serializer.Serialize("smoke-roundtrip.Vanaheim",active)) return 7;
            trace << "saved=1" << std::endl;
            std::ofstream("smoke-broken.Vanaheim") << "Scene: invalid\nGameObjects: [{NameComponent: {Name: incomplete}}]";
            if (serializer.Deserialize("smoke-broken.Vanaheim",active,nullptr) ||
                active->GetObjects().size()!=objects || active->GetObjects().front()!=first) return 8;
            trace << "rejectedBrokenScene=1" << std::endl;
            if (!serializer.Deserialize("smoke-roundtrip.Vanaheim",active,nullptr)) return 9;
            if (active->GetObjects().size()!=objects || active->GetLighting().exposure!=lighting.exposure ||
                active->GetLighting().environment!=lighting.environment ||
                active->GetLighting().lights[0].intensity!=lighting.lights[0].intensity) return 10;
            barrier=active->GetObjectByName("Barrier 1");
            auto* track=active->GetObjectByName("Track");
            if(!barrier || !track || barrier->Parent()!=track ||
                barrier->GetComponent<RenderComponent>()->GetCanRenderComponent() ||
                !track->GetComponent<RenderComponent>()->GetCanRenderComponent())return 19;
            barrier->GetComponent<RenderComponent>()->SetCanRenderComponent(true);
            trace << "meshVisibilityRoundTrip=1" << std::endl;
            trace << "reloaded=1" << std::endl;
        }
        if(smoke && (frames==7 || frames==9))
        {
            auto* active=m_pSceneManager->GetActiveGameScene();
            auto* camera=active->GetSceneCamera()->GetComponent<TransformComponent>();
            if(frames==7)
            {
                originalEye=camera->GetPosition();
                originalAngles=camera->GetLocalRotationRadians();
                camera->Translate(0,14,44);
                camera->Rotate(27,0,0);
            }
            else
            {
                if(FAILED(m_pGraphics->ValidateGameTarget()) ||
                   !MoveFileExA("smoke-scene.bmp","smoke-landscape.bmp",MOVEFILE_REPLACE_EXISTING)) return 17;
                camera->Translate(originalEye);
                camera->SetLocalRotation(originalAngles);
            }
        }
        // Change just one lighting control per frame, then restore for the final comparison.
        if (smoke && frames>=12 && frames<=14)
        {
            auto* active=m_pSceneManager->GetActiveGameScene();
            if (!active) return 23;
            if (frames==12) baselineLights=active->GetLighting();
            else
            {
                const char* path=frames==13 ? "smoke-sky-fill.bmp" : "smoke-hard-shadows.bmp";
                if (FAILED(m_pGraphics->ValidateGameTarget()) ||
                    !MoveFileExA("smoke-scene.bmp",path,MOVEFILE_REPLACE_EXISTING)) return 24;
                std::ifstream original("smoke-before.bmp",std::ios::binary), variant(path,std::ios::binary);
                const std::vector<char> a{std::istreambuf_iterator<char>(original),std::istreambuf_iterator<char>()};
                const std::vector<char> b{std::istreambuf_iterator<char>(variant),std::istreambuf_iterator<char>()};
                if (a.size()!=b.size() || a==b) return 25;
                std::ofstream("smoke-rendering.txt",std::ios::app) << path << " differs from baseline" << std::endl;
            }
            auto settings=baselineLights;
            if (frames==12) settings.skyFill=0.f;
            if (frames==13) settings.shadowSoftness=0.f;
            active->SetLighting(settings);
        }
        if (smoke && frames == 15)
		{
			const auto* scene = m_pSceneManager->GetActiveGameScene();
			const HRESULT hr = m_pGraphics->ValidateGameTarget();
            const auto& samples=profile.history;
            if(samples.Count()!=frames || !samples.At(7).playing || samples.Latest().playing ||
               samples.Latest().draws==0 || samples.Latest().shadows==0 ||
               !(samples.Stats().mean>0) || !samples.Save("smoke-profile.txt"))return 26;
            std::ofstream report("smoke-result.txt");
			report << "frames=" << frames << "\nreadback=" << std::hex << hr
				<< "\nenvironment=" << (scene ? scene->GetEnvironmentStatus() : E_FAIL)
                << "\nshadow=" << (scene ? scene->GetShadowStatus() : E_FAIL)
				<< "\nculled=" << std::dec << (scene ? scene->Culled() : 0)
                << "\nshadowDraws=" << std::dec << (scene ? scene->GetShadowDraws() : 0)
				<< "\nindexedDraws=" << m_pGraphics->GetDrawCalls()
				<< "\nsubmittedIndices=" << m_pGraphics->GetSubmittedIndices()
				<< "\npresent=" << std::hex << m_pGraphics->GetLastPresentStatus() << '\n';
			const bool validated = scene && scene->Culled()>0 && scene->GetEnvironmentStatus() == S_OK && scene->GetShadowStatus() == S_OK && scene->GetShadowDraws() > 0 && m_pGraphics->GetDrawCalls() > scene->GetShadowDraws() && SUCCEEDED(hr) && SUCCEEDED(m_pGraphics->GetLastPresentStatus()) && report.good();
            if(!validated)return 3;
        }
        // Keep frame 15 as the rendering baseline. Exercise the editor on
        // subsequent frames without changing the saved comparison image.
        if(smoke && frames==172){
            std::ifstream palette("smoke-qol12.txt");
            std::string row;
            for(int n=69;n<=74;++n){
                if(!std::getline(palette,row) || row.find("VE-QOL-12 "+std::to_string(n)+" ")!=0 ||
                   row.find(" ok=1")==std::string::npos)return 29;
            }
            m_pInputManager->QuitGame();
            return 0;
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