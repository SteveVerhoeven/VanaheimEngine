#include "VanirPCH.h"
#include "ViewportUI.h"

#include <Graphics.h>
#include <Window.h>
#include <Scene.h>
#include <SceneCameraMovement.h>

#include "OpenSceneCommand.h"
#include "Vanir.h"
#include "AssetShelf.h"
#include <cmath>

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
	if (!m_RenderUI)
    {
        m_MouseInWindow = false;
        auto* camera = Locator::GetSceneManagerService()->GetActiveGameScene()->GetSceneCamera();
        if (auto* move = camera->GetComponent<SceneCameraMovement>()) move->SetMouseInViewport(false);
        m_axis = -1;
        return;
    }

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
    const auto imageOrigin = ImGui::GetItemRectMin();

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
			if (_wcsicmp(fullPath.extension().c_str(),L".Vanaheim")!=0) Shelf::Drop(fullPath);
            else if (pOpenSceneCommand)
            {
                pOpenSceneCommand->SetPath(fullPath);
                pOpenSceneCommand->Execute();
            }
		}	

		ImGui::EndDragDropTarget();
	}

	DrawHandles(imageOrigin, imageSize);
    // Mouse check
	SceneCameraMovement* pSceneCameraMovement{ Locator::GetSceneManagerService()->GetActiveGameScene()->GetSceneCamera()->GetComponent<SceneCameraMovement>() };
	if (pSceneCameraMovement) pSceneCameraMovement->SetMouseInViewport(m_MouseInWindow);

    // Close window
	EndWindowBase();

	// Remove padding style
	ImGui::PopStyleVar();
}
 
void ViewportUI::DrawHandles(ImVec2 origin, ImVec2 size)
{
    using namespace DirectX;
    auto* inspector = Locator::GetEditorService()->GetUI<InspectorUI>();
    auto* selected = inspector->GetHighlightedCameraGameobject();
    if (!ImGui::IsMouseDown(0) || selected != m_dragTarget) m_axis = -1;
    auto* transform = selected ? selected->GetComponent<TransformComponent>() : nullptr;
    auto* camera = Locator::GetSceneCameraService();
    if (!transform || !camera) return;

    auto pos = transform->GetPosition();
    const auto vp = XMLoadFloat4x4(&camera->GetViewProjection());
    auto project = [&](XMFLOAT3 point, ImVec2& result)
    {
        XMFLOAT4 clip;
        XMStoreFloat4(&clip, XMVector3Transform(XMLoadFloat3(&point), vp));
        if (clip.w <= .001f || clip.z < 0 || clip.z > clip.w) return false;
        result = {origin.x + size.x*.5f*(1+clip.x/clip.w), origin.y + size.y*.5f*(1-clip.y/clip.w)};
        return true;
    };
    ImVec2 center;
    if (!project(pos, center)) return;
    const auto mouse = ImGui::GetMousePos();
    auto* draw = ImGui::GetWindowDrawList();
    draw->PushClipRect(origin, {origin.x+size.x, origin.y+size.y}, true);
    const ImU32 colors[] = {IM_COL32(241,86,69,255), IM_COL32(108,225,123,255), IM_COL32(79,167,255,255)};
    for (int i=0; i<3; ++i)
    {
        XMFLOAT3 end = pos;
        if (i==0) end.x+=1; else if (i==1) end.y+=1; else end.z+=1;
        ImVec2 tip;
        if (!project(end,tip)) continue;
        const float x=tip.x-center.x, y=tip.y-center.y;
        const float len=std::sqrt(x*x+y*y);
        if (len < .2f) continue;
        tip = {center.x+54*x/len,center.y+54*y/len};
        const float dx=mouse.x-tip.x, dy=mouse.y-tip.y;
        const bool hot=m_MouseInWindow && dx*dx+dy*dy<81;
        if (hot && m_axis<0 && ImGui::IsMouseClicked(0))
        {
            m_axis=i;
            m_dragTarget=selected;
            m_unitsPerPixel={x/(len*len),y/(len*len)};
            inspector->RecordTransform();
        }
        draw->AddLine(center,tip,colors[i],2.f);
        draw->AddCircleFilled(tip,(hot || i==m_axis)?7.f:5.f,colors[i]);
        const char* labels[] = {"X","Y","Z"};
        draw->AddText({tip.x+7,tip.y-8},colors[i],labels[i]);
    }
    draw->PopClipRect();
    if (m_axis>=0 && !ImGui::IsMouseClicked(0))
    {
        const auto d=ImGui::GetIO().MouseDelta;
        const float move=d.x*m_unitsPerPixel.x+d.y*m_unitsPerPixel.y;
        if (m_axis==0) pos.x+=move; else if (m_axis==1) pos.y+=move; else pos.z+=move;
        if (move != 0) transform->Translate(pos);
    }
}
