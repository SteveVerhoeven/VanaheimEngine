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
    filter.Draw("Filter", -60.f);
    // Displaying all game objects
	const std::vector<GameObject*>& gameObjects{ Locator::GetSceneManagerService()->GetActiveGameScene()->GetObjects() };
	const size_t nbrOfGameObjects{ gameObjects.size() };
	for (size_t i{}; i < nbrOfGameObjects; ++i)
	{
		bool deleteGameObject{ false };

		NameComponent* pNameComponent{ gameObjects[i]->GetComponent<NameComponent>() };

		if (!pNameComponent || !filter.PassFilter(pNameComponent->GetName().c_str())) continue;
        ImGuiTreeNodeFlags flags{ ((m_pInspectorUI->GetHighlightedCameraGameobject() == gameObjects[i]) ? ImGuiTreeNodeFlags_Selected : 0) | ImGuiTreeNodeFlags_OpenOnArrow };
		flags |= ImGuiTreeNodeFlags_SpanAvailWidth;
		bool opened{ ImGui::TreeNodeEx((void*)(i), flags, "%s", pNameComponent->GetName().c_str()) };
		
		// If an item in the hierarchy is clicked then set the selected object and push the pointer to the inspector ui
		if (ImGui::IsItemClicked())
		{
			m_pInspectorUI->SetHighlightedGameObject(gameObjects[i]);
		}

		if (opened)
		{
			ImGui::TreePop();
		}

		// Right click on empty space in hierarchy
		if (ImGui::BeginPopupContextItem())
		{
			if (gameObjects[i] != m_pScene->GetSceneCamera() && ImGui::MenuItem("Destroy Game Object"))
			{
				deleteGameObject = true;		// Delay the deletion to prevent code from breaking due to a possible to early delete
				ImGui::CloseCurrentPopup();
			}

			ImGui::EndPopup();
		}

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
}
