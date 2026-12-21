#pragma once
#include "UI.h"
#include <string>
#include <memory>
class CameraComponent;
class RenderComponent;
class LightComponent;
class Texture;
class EditorHistory;

class GameObject;
class InspectorUI final : public UI, public Subject
{
	public:
		InspectorUI();
		~InspectorUI();

		InspectorUI(const InspectorUI&) = delete;
		InspectorUI& operator=(const InspectorUI&) = delete;
		InspectorUI(InspectorUI&&) = delete;
		InspectorUI& operator=(InspectorUI&&) = delete;

		void Initialize(const Vanir& vEditor) override;
		void Update() override;
		void FixedUpdate() override;
		void ShowWindow() override;
		
		void RecordTransform();
        void MoveGroup(const DirectX::XMFLOAT3& value);
        bool Attach(GameObject* target);
        void Select(GameObject* object,bool extend);
        bool Selected(GameObject* object) const;
        std::vector<GameObject*> Selection() const;
        struct MeshSelection {
            std::vector<RenderComponent*> editable;
            int enabled=0,locked=0;
            bool Mixed() const { return enabled>0 && enabled<int(editable.size()); }
        };
        MeshSelection SelectedMeshes() const;
        void SetMeshRendering(bool enabled);
        void EditGroup(const DirectX::XMFLOAT3& offset,bool render);
        bool CanRestore(bool redo) const;
        EditorHistory& History() const { return *m_history; }
        void Restore(bool redo);
        void SetHighlightedGameObject(GameObject* pGameObject);
		GameObject* GetHighlightedCameraGameobject() const { return m_life.expired()?nullptr:m_pGameObject; }

	protected:
	
	private:
        friend class EditorSession;
		GameObject* m_pGameObject;
        std::weak_ptr<int> m_life;
        std::shared_ptr<Texture> m_previews[3];
        bool m_reveal=false;
        struct Ref { GameObject* object; std::weak_ptr<int> life; };
        std::vector<Ref> m_others;
        Ref m_pin{};
        std::shared_ptr<Texture> m_sphere;
        std::unique_ptr<EditorHistory> m_history;
        
		
		bool CanRemove(void*) const { return false; }
        bool CanRemove(CameraComponent*) const;
        bool CanRemove(LightComponent*) const {return true;}
        void Draw();
		bool DrawXMFlOAT2Controlls(const std::string& label, float* values, const float columnWidth = 100.f, const float resetValue = 0.f, const float min = 0.f, const float max = 0.f);
		bool DrawXMFlOAT3Controlls(const std::string& label, float* values, const float columnWidth = 100.f, const float resetValue = 0.f, const float min = 0.f, const float max = 0.f);
		bool DrawXMINT2Controlls(const std::string& label, int* values, const float columnWidth = 100.f, const int resetValue = 0, const int min = 0.f, const int max = 0.f);
		bool DrawXMINT3Controlls(const std::string& label, int* values, const float columnWidth = 100.f, const int resetValue = 10, const int min = 0.f, const int max = 0.f);
		void DrawComponents();
        void DrawMeshRendering();
		void AddComponent();

		template<typename T, typename UIFunction>
		void DrawSingleComponent(const std::string& name, UIFunction uiFunction);
};

template<typename T, typename UIFunction>
inline void InspectorUI::DrawSingleComponent(const std::string& name, UIFunction uiFunction)
{
	const ImGuiTreeNodeFlags treeNodeFlags{ ImGuiTreeNodeFlags_DefaultOpen | 
											ImGuiTreeNodeFlags_AllowItemOverlap | 
											ImGuiTreeNodeFlags_Framed |
											ImGuiTreeNodeFlags_SpanAvailWidth |
											ImGuiTreeNodeFlags_FramePadding };
	if (m_pGameObject->HasComponent<T>())
	{
		// Get the component of the gameobject
		T* pComponent{m_pGameObject->GetComponent<T>()};

		// Retrieve the current available content region
		ImVec2 contentRegionAvailable{ ImGui::GetContentRegionAvail() };

		// Set the style for the Tree node
		ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2{ 4, 4 });
		const float lineHeight{ GImGui->Font->FontSize + GImGui->Style.FramePadding.y * 2.f };
		ImGui::Separator();
		bool open{ ImGui::TreeNodeEx((void*)typeid(T).hash_code(), treeNodeFlags, name.c_str()) };
		ImGui::PopStyleVar();
		
		// Button
		if (CanRemove(pComponent)) ImGui::SameLine(contentRegionAvailable.x - lineHeight * 1.5f);
		ImGui::PushID(pComponent);
		if (CanRemove(pComponent) && ImGui::Button("...", ImVec2{ lineHeight, lineHeight }))
		{
			ImGui::OpenPopup("ComponentSettings");
		}

		bool removeComponent{ false };
		if (ImGui::BeginPopup("ComponentSettings"))
		{
			if (ImGui::MenuItem("Remove component"))
				removeComponent = true;

			ImGui::EndPopup();
		}

		ImGui::PopID();
		if (open)
		{
			uiFunction(pComponent);
			ImGui::TreePop();
		}
		
		if (removeComponent)
			m_pGameObject->RemoveComponent<T>();
	}
}