#include "VanirPCH.h"
#include "HierarchyUI.h"
#include "Scene.h"
#include "Vanir.h"
#include "Glyph.h"
#include <unordered_map>
#include <functional>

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
    m_pScene=Locator::GetSceneManagerService()->GetActiveGameScene();
    if(!m_pScene) return;
    const auto& objects=m_pScene->GetObjects();
    filter.Draw("##Filter",-82.f);
    ImGui::SameLine();
    if(ImGui::SmallButton("Clear"))filter.Clear();
    ImGui::SameLine();
    if(ImGui::SmallButton("+")) ImGui::OpenPopup("Create");
    if(ImGui::BeginPopup("Create")){
        if(ImGui::MenuItem("Empty object")) m_pScene->AddEmptyGameObject();
        if(ImGui::MenuItem("Camera")) m_pScene->AddCamera();
        ImGui::EndPopup();
    }
    static std::string status;
    auto receive=[&](GameObject* target){
        if(!ImGui::BeginDragDropTarget()) return;
        if(auto* data=ImGui::AcceptDragDropPayload("VANIR_OBJECT")){
            auto id=*static_cast<const GameObject::Id*>(data->Data);
            for(auto* obj:objects) if(obj->ObjectId()==id){
                m_pInspectorUI->SetHighlightedGameObject(obj);
                status=m_pInspectorUI->Attach(target)?"":"Cannot attach. Check locks, cycles or incompatible scales.";
                break;
            }
        }
        ImGui::EndDragDropTarget();
    };
    if(ImGui::SmallButton("Scene root") && current && current->Parent())
        status=m_pInspectorUI->Attach(nullptr)?"":"Cannot detach this transform.";
    receive(nullptr);
    if(ImGui::IsItemHovered())ImGui::SetTooltip("Drop here or click to unparent");
    ImGui::SameLine();
    ImGui::TextDisabled("%u / %u selected",unsigned(m_pInspectorUI->Selection().size()),unsigned(objects.size()));
    if(!status.empty()){ImGui::TextWrapped("%s",status.c_str());if(ImGui::IsItemClicked())status.clear();}
    ImGui::BeginChild("Objects");
    std::unordered_map<GameObject*,std::vector<GameObject*>> children;
    for(auto* obj:objects) children[obj->Parent()].push_back(obj);
    static GameObject::Id edit=0;
    static char buffer[256]{};
    static bool focus=false;
    auto rename=[](GameObject* obj){
        edit=obj->ObjectId();focus=true;
        strncpy_s(buffer,sizeof(buffer),obj->GetComponent<NameComponent>()->GetName().c_str(),_TRUNCATE);
    };
    if(current && !current->locked && !ImGui::GetIO().WantTextInput && ImGui::IsKeyPressed(ImGuiKey_F2,false)) rename(current);
    std::function<void(GameObject*)> row=[&](GameObject* obj){
        auto* name=obj->GetComponent<NameComponent>();
        if(!name)return;
        auto title=name->GetName();
        if(title.empty())title="Unnamed";
        if(!filter.PassFilter(title.c_str()))return;
        ImGui::PushID(obj);
        const bool branch=!filter.IsActive() && children.count(obj)!=0;
        bool open=false;
        if(branch){
            if(reveal) for(auto* a=current->Parent();a;a=a->Parent())if(a==obj)ImGui::SetNextItemOpen(true);
            open=ImGui::TreeNodeEx("##children",ImGuiTreeNodeFlags_NoTreePushOnOpen|ImGuiTreeNodeFlags_OpenOnArrow);
            ImGui::SameLine();
        }else {ImGui::Dummy({ImGui::GetFontSize(),1});ImGui::SameLine();}
        const auto a=ImGui::GetCursorScreenPos();
        const auto width=(std::max)(26.f,ImGui::GetContentRegionAvail().x-52.f);
        if(edit==obj->ObjectId()){
            if(focus){ImGui::SetKeyboardFocusHere();focus=false;}
            ImGui::SetNextItemWidth(width);
            if(ImGui::InputText("##rename",buffer,sizeof(buffer),ImGuiInputTextFlags_EnterReturnsTrue)){
                if(buffer[0]) name->SetName(std::string(buffer));
                edit=0;
            }else if(ImGui::IsItemDeactivated())edit=0;
        }else{
            ImGui::PushStyleColor(ImGuiCol_Header,IM_COL32(29,93,158,255));
            if(ImGui::Selectable("##object",m_pInspectorUI->Selected(obj),0,{width,ImGui::GetFontSize()+3}))
                m_pInspectorUI->Select(obj,ImGui::GetIO().KeyCtrl || ImGui::GetIO().KeyShift);
            ImGui::PopStyleColor();
            auto* d=ImGui::GetWindowDrawList();
            Glyph::Draw(d,a,ImGui::GetFontSize(),obj->HasComponent<CameraComponent>()?Glyph::Camera:
                obj->HasComponent<ModelComponent>()?Glyph::Cube:Glyph::Document);
            d->PushClipRect(a,{a.x+width,a.y+ImGui::GetTextLineHeight()+4},true);
            d->AddText({a.x+ImGui::GetFontSize()+4,a.y},ImGui::GetColorU32(obj->Hidden()?ImGuiCol_TextDisabled:ImGuiCol_Text),title.c_str());
            d->PopClipRect();
            if(current==obj && reveal)ImGui::SetScrollHereY(.5f);
            if(ImGui::IsItemHovered())ImGui::SetTooltip("%s\nDrag to parent   F2 rename   Ctrl add",title.c_str());
            if(!obj->locked && ImGui::BeginDragDropSource()){
                auto id=obj->ObjectId();
                ImGui::SetDragDropPayload("VANIR_OBJECT",&id,sizeof(id));
                ImGui::TextUnformatted(title.c_str());ImGui::EndDragDropSource();
            }
            receive(obj);
            if(ImGui::BeginPopupContextItem()){
                if(!obj->locked && ImGui::MenuItem("Rename","F2"))rename(obj);
                if(obj->Parent() && ImGui::MenuItem("Detach")){
                    m_pInspectorUI->SetHighlightedGameObject(obj);
                    if(!m_pInspectorUI->Attach(nullptr))status="Cannot detach this transform.";
                }
                if(ImGui::MenuItem("Delete",nullptr,false,!obj->locked && children.count(obj)==0)){
                    obj->SetRemoveFlag();m_pScene->SetCleanSeneFlag();
                    m_pInspectorUI->SetHighlightedGameObject(nullptr);
                }
                ImGui::EndPopup();
            }
        }
        ImGui::SameLine();
        if(ImGui::SmallButton(obj->hidden?"-":"V"))obj->hidden=!obj->hidden;
        if(ImGui::IsItemHovered())ImGui::SetTooltip("Toggle visibility of this branch");
        ImGui::SameLine();
        if(ImGui::SmallButton(obj->locked?"L":"."))obj->locked=!obj->locked;
        if(ImGui::IsItemHovered())ImGui::SetTooltip("Lock or unlock editing");
        if(open){ImGui::Indent();for(auto* child:children.at(obj))row(child);ImGui::Unindent();}
        ImGui::PopID();
    };
    if(filter.IsActive()){for(auto* obj:objects)row(obj);}
    else if(children.count(nullptr))for(auto* obj:children.at(nullptr))row(obj);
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
