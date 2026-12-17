#include "VanirPCH.h"
#include "CameraViewportUI.h"

#include "Graphics.h"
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
	ID3D11ShaderResourceView* pSRV{ pGraphics->GetShaderResourceView_Camera() };
	const auto available=ImGui::GetContentRegionAvail();
    const float width=(std::max)(1.f,(std::min)(available.x,available.y*16.f/9.f));
    const float height=width*9.f/16.f;
    const auto origin=ImGui::GetCursorPos();
    ImGui::SetCursorPos({origin.x+(available.x-width)*.5f,origin.y+(available.y-height)*.5f});
    ImGui::Image(pSRV, ImVec2{ width, height });

    EndWindowBase();

	ImGui::PopStyleVar();
}