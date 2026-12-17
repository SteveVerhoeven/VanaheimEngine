#include "VanirPCH.h"
#include "HierarchyUI.h"
#include "Scene.h"
#include "Vanir.h"

HierarchyUI::HierarchyUI()
			: UI("Hierarchy")
			, m_pScene(nullptr)
			, m_pInspectorUI(nullptr)
{}
HierarchyUI::~HierarchyUI()
{}

void HierarchyUI::Initialize(const Vanir& vEditor)
{
	m_pScene = Locator::GetSceneManagerService()->GetActiveGameScene();
	m_pInspectorUI = vEditor.GetUI<InspectorUI>();
}
void HierarchyUI::Update()
{}
void HierarchyUI::FixedUpdate()
{}
void HierarchyUI::ShowWindow()
{
	if (!m_RenderUI)
		return;

	ImGuiWindowFlags window_flags{};
	BeginWindowBase(window_flags);
	Draw();
	EndWindowBase();
}

void HierarchyUI::Draw()
{
	static ImGuiTextFilter filter;
    static GameObject* previous=nullptr;
    auto* current=m_pInspectorUI->GetHighlightedCameraGameobject();
    const bool reveal=current && current!=previous;
    previous=current;
    if (reveal && current->HasComponent<NameComponent>())
    {
        const auto& name = current->GetComponent<NameComponent>()->GetName();
        if (!filter.PassFilter(name.empty() ? "Unnamed" : name.c_str())) filter.Clear();
    }
    filter.Draw("Search", -56.f);
    ImGui::SameLine();
    if (ImGui::Button("Clear")) filter.Clear();
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Clear the hierarchy search filter");
    ImGui::BeginChild("Objects");
    m_pScene=Locator::GetSceneManagerService()->GetActiveGameScene();
    if (!m_pScene)
    {
        ImGui::TextDisabled("No active scene");
        ImGui::EndChild();
        return;
    }
    // Displaying all game objects
	const std::vector<GameObject*>& gameObjects{ m_pScene->GetObjects() };
	const size_t nbrOfGameObjects{ gameObjects.size() };
	for (size_t i{}; i < nbrOfGameObjects; ++i)
	{
		bool deleteGameObject{ false };

		NameComponent* pNameComponent{ gameObjects[i]->GetComponent<NameComponent>() };

		if (!pNameComponent) continue;
        const char* displayName = pNameComponent->GetName().empty() ? "Unnamed" : pNameComponent->GetName().c_str();
        if (!filter.PassFilter(displayName)) continue;
        ImGui::PushID(gameObjects[i]);
        const bool active=current==gameObjects[i];
        if(active) ImGui::PushStyleColor(ImGuiCol_Header,IM_COL32(29,93,158,255));
        if(ImGui::Selectable(displayName,active))
            m_pInspectorUI->SetHighlightedGameObject(gameObjects[i]);
        if(active) ImGui::PopStyleColor();
        if(active && reveal) ImGui::SetScrollHereY(.5f);
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", displayName);
        
		if (ImGui::BeginPopupContextItem())
		{
			if (gameObjects[i] != m_pScene->GetSceneCamera() && ImGui::MenuItem("Destroy Game Object"))
			{
				deleteGameObject = true;		// Delay the deletion to prevent code from breaking due to a possible to early delete
				ImGui::CloseCurrentPopup();
			}

			ImGui::EndPopup();
		}

		ImGui::PopID();
		if (deleteGameObject)
		{
			// Set the gameobject to be removed
			gameObjects[i]->SetRemoveFlag();
			// Set the scene to be cleaned
			m_pScene->SetCleanSeneFlag();
			// Set the target of the inspector UI back to nullptr
			m_pInspectorUI->SetHighlightedGameObject(nullptr);
		}
	}

	// If a click happened in the window then reset the selected object and set the object in the inspector ui to nullptr
	if (ImGui::IsMouseClicked(0) && ImGui::IsWindowHovered() && !ImGui::IsAnyItemHovered())
	{
		m_pInspectorUI->SetHighlightedGameObject(nullptr);
	}

	// Right click on empty space in hierarchy
	if (ImGui::BeginPopupContextWindow(0, 1, false))
	{
		if (ImGui::MenuItem("Create empty Game Object"))
		{
			m_pScene->AddEmptyGameObject();
			ImGui::CloseCurrentPopup();
		}
		if (ImGui::MenuItem("Create camera"))
		{
			m_pScene->AddCamera();
			ImGui::CloseCurrentPopup();
		}

		ImGui::EndPopup();
	}
    ImGui::EndChild();
}
