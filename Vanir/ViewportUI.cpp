#include "VanirPCH.h"
#include "ViewportUI.h"

#include <Graphics.h>
#include <Window.h>
#include <Scene.h>
#include <SceneCameraMovement.h>

#include "OpenSceneCommand.h"

ViewportUI::ViewportUI()
		   : UI("Viewport")
		   , m_MouseInWindow(false)
{}
ViewportUI::~ViewportUI()
{}

void ViewportUI::Initialize(const Vanir& /*vEditor*/)
{}
void ViewportUI::Update()
{}
void ViewportUI::FixedUpdate()
{}
void ViewportUI::ShowWindow()
{
	if(!m_RenderUI)
		return;

	// Remove padding from the window
	PushStyle_RemovePadding();

	// Begin window with these flags
	ImGuiWindowFlags window_flags{};
	window_flags |= ImGuiWindowFlags_NoScrollbar;
	window_flags |= ImGuiWindowFlags_NoScrollWithMouse;
    BeginWindowBase(window_flags);

    // Docked and floating viewports use the same letterboxed display.
    const auto available=ImGui::GetContentRegionAvail();
    const float width=(std::max)(1.f,(std::min)(available.x,available.y*16.f/9.f));
    const ImVec2 imageSize{width,width*9.f/16.f};
    const auto origin=ImGui::GetCursorPos();
    ImGui::SetCursorPos({origin.x+(available.x-imageSize.x)*.5f,origin.y+(available.y-imageSize.y)*.5f});

    // Display the image
	Graphics* pGraphics{ Locator::GetGraphicsService() };
	ID3D11ShaderResourceView* pSRV{ pGraphics->GetShaderResourceView_Game() };
	ImGui::Image(pSRV, imageSize);
    m_MouseInWindow=ImGui::IsItemHovered();

	// Drag Drop
	if(ImGui::BeginDragDropTarget())
	{
		if(const ImGuiPayload * payload{ ImGui::AcceptDragDropPayload("CONTENT_BROWSER_ITEM") })
		{
			const wchar_t* path{ (const wchar_t*)payload->Data };

			const std::filesystem::path relativeFilePath{ path };
			const std::filesystem::path preRelativeFilePath{ "../Game/Assets/" };
			const std::filesystem::path fullPath{ preRelativeFilePath / relativeFilePath };

			// Get the openscene command
			InputManager* pInputManager{ Locator::GetInputManagerService() };
			Command* pCommand{ pInputManager->GetCommand({ KeyboardButton::L_CTRL, KeyboardButton::O }) };
			OpenSceneCommand* pOpenSceneCommand{ dynamic_cast<OpenSceneCommand*>(pCommand) };
			if (pOpenSceneCommand)
            {
                pOpenSceneCommand->SetPath(fullPath);
                pOpenSceneCommand->Execute();
            }
		}	

		ImGui::EndDragDropTarget();
	}

	// Mouse check
	SceneCameraMovement* pSceneCameraMovement{ Locator::GetSceneManagerService()->GetActiveGameScene()->GetSceneCamera()->GetComponent<SceneCameraMovement>() };
	if (pSceneCameraMovement) pSceneCameraMovement->SetMouseInViewport(m_MouseInWindow);

    // Close window
	EndWindowBase();

	// Remove padding style
	ImGui::PopStyleVar();
}
