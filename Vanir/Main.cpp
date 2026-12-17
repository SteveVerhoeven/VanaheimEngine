// >----------------------------------< //
// > Copyright 2022 - Vanaheim Game   < //
// > Author: Steve Verhoeven		  < //
// >----------------------------------< //
#include "VanirPCH.h"

// Visual Leak Detector
#if defined(DEBUG) | defined(_DEBUG)
#include <vld.h>
#endif

// Project includes
#include "VanaheimEngine.h"
#include "Vanir.h"
#include "VGame.h"
#include "Window.h"
#include <objbase.h>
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
int CALLBACK WinMain(HINSTANCE hInstance, HINSTANCE /*hPrevInstance*/, LPSTR /*lpCmdLine*/, int /*nShowCmd*/)
{	
	// Create the engine object & Initialize it
	ComScope com;
	if (FAILED(com.result)) return 1;
	VanaheimEngine vEngine{};
	if (!vEngine.Initialize(hInstance)) return 2;

	// Create the editor object & Initialize it
	Vanir vanir{ "Vanir the Vaneheim Editor" };
	vanir.Initialize();

	// Create the game object & Initialize it
	VGame game{ "Totally awesome game" };
	game.Initialize();

	// Post initialize game & editor
	game.PostInitialize();
	vanir.PostInitialize();
	
	// Set engine to fullscreen standard
	//Locator::GetWindowService()->SetFullScreen(true);

	// Provide the editor to the locator
	Locator::ProvideEditorService(&vanir);

	// Run the engine loop
	return vEngine.EngineLoop(vanir);
}