// >----------------------------------< //
// > Copyright 2022 - Vanaheim Game   < //
// > Author: Steve Verhoeven		  < //
// >----------------------------------< //
#include "VanirPCH.h"

// Visual Leak Detector
#if !defined(_WIN64) && (defined(DEBUG) || defined(_DEBUG))
#include <vld.h>
#endif

// Project includes
#include "VanaheimEngine.h"
#include "Vanir.h"
#include "VGame.h"
#include "ColdwatchMission.h"
#include "Window.h"
#include <objbase.h>
#include "Scene.h"
#include "SceneSerializer.h"
#include <cstring>
#pragma comment(lib, "ole32.lib")

namespace
{
	struct ComScope
	{
		HRESULT result = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
		~ComScope() { if (SUCCEEDED(result)) CoUninitialize(); }
	};
}

// Application Entry Point - References:
// - https://docs.microsoft.com/en-us/windows/win32/learnwin32/winmain--the-application-entry-point
// - https://docs.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-winmain
int CALLBACK WinMain(HINSTANCE hInstance, HINSTANCE /*hPrevInstance*/, LPSTR commandLine, int /*nShowCmd*/)
{	
    // CI launches a second copy inside the isolated recovery directory. Force
    // interruption after the real serializer flushes and before atomic replacement.
    if(commandLine && std::strcmp(commandLine,"--interrupt-recovery-probe")==0){
        if(!GetEnvironmentVariableA("VANAHEIM_SMOKE",nullptr,0) ||
            !GetEnvironmentVariableA("GITHUB_ACTIONS",nullptr,0) ||
            GetFileAttributesA("session.lock")==INVALID_FILE_ATTRIBUTES ||
            GetFileAttributesA("pending")==INVALID_FILE_ATTRIBUTES)return 80;
        Scene probe;
        SceneSerializer writer;
        writer.Serialize("Auto-0.Vanaheim",&probe,[]{
            TerminateProcess(GetCurrentProcess(),81);
        });
        return 82;
    }
	// Create the engine object & Initialize it
	ComScope com;
	if (FAILED(com.result)) return 1;
	VanaheimEngine vEngine{};
	if (!vEngine.Initialize(hInstance)) return 2;

	// Create the editor object & Initialize it
	Vanir vanir{ "Vanir the Vaneheim Editor" };
	vanir.Initialize();

	// Create the game object & Initialize it
    VGame game{ "Coldwatch" };
    const bool station=commandLine && std::strcmp(commandLine,"--coldwatch")==0;
    if(station){
        try{
            auto* scenes=Locator::GetSceneManagerService();
            auto* scene=new Scene();
            scenes->AddGameScene(scene);
            scene->ActivateScene();
            scenes->Initialize();
            scenes->PostInitialize();
            auto* eye=scene->GetSceneCamera();
            eye->GetComponent<CameraComponent>()->SetFOV(DirectX::XMConvertToRadians(65.f));
            eye->GetComponent<TransformComponent>()->Translate(0,5,-4);
            eye->GetComponent<TransformComponent>()->Rotate(14,0,0);
            BuildSignalStation(*scene);
            vanir.RequestMission();
        }catch(const std::exception& ex){
            if(GetEnvironmentVariableA("VANAHEIM_SMOKE",nullptr,0))
                std::ofstream("smoke-errors.txt",std::ios::app)<<ex.what()<<std::endl;
            else MessageBoxA(nullptr,ex.what(),"Could not load Coldwatch",MB_ICONERROR|MB_OK);
            return 5;
        }
    }else{
        game.Initialize();
        game.PostInitialize();
    }
	vanir.PostInitialize();
	
	// Set engine to fullscreen standard
	//Locator::GetWindowService()->SetFullScreen(true);

	// Provide the editor to the locator
	Locator::ProvideEditorService(&vanir);

	// Run the engine loop
	return vEngine.EngineLoop(vanir);
}