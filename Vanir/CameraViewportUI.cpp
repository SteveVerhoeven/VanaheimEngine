#include "VanirPCH.h"
#include "CameraViewportUI.h"

#include "Graphics.h"
#include "Vanir.h"
#include "Window.h"

CameraViewportUI::CameraViewportUI()
				 : UI("CameraViewport")
{}
CameraViewportUI::~CameraViewportUI()
{}

void CameraViewportUI::Initialize(const Vanir& /*vEditor*/)
{}
void CameraViewportUI::Update()
{
}
void CameraViewportUI::FixedUpdate()
{
}
void CameraViewportUI::ShowWindow()
{
	if (!m_RenderUI)
		return;

	PushStyle_RemovePadding();

	ImGuiWindowFlags window_flags{};
	BeginWindowBase(window_flags);

	Graphics* pGraphics{ Locator::GetGraphicsService() };
	auto* selected = Locator::GetEditorService()->GetUI<InspectorUI>()->GetHighlightedCameraGameobject();
    const bool preview = selected && selected->HasComponent<CameraComponent>() && selected->GetComponent<CameraComponent>()->previewEnabled;
    auto* pSRV = preview ? pGraphics->GetShaderResourceView_Camera() : pGraphics->GetShaderResourceView_Game();
	const auto available=ImGui::GetContentRegionAvail();
    const float width=(std::max)(1.f,(std::min)(available.x,available.y*16.f/9.f));
    const float height=width*9.f/16.f;
    const auto origin=ImGui::GetCursorPos();
    ImGui::SetCursorPos({origin.x+(available.x-width)*.5f,origin.y+(available.y-height)*.5f});
    ImGui::Image(pSRV, ImVec2{ width, height });

    if (!preview)
    {
        const auto corner = ImGui::GetItemRectMin();
        ImGui::GetWindowDrawList()->AddText({corner.x+8,corner.y+8},IM_COL32_WHITE,"Scene | Select a camera to preview");
    }
    EndWindowBase();

	ImGui::PopStyleVar();
}