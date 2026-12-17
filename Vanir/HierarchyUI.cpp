#include "VanirPCH.h"
#include "HierarchyUI.h"
#include "EditorHistory.h"
#include "Scene.h"
#include "Vanir.h"
#include "Glyph.h"
#include <unordered_map>
#include <unordered_set>
#include <functional>
#include <map>
#include "SceneSerializer.h"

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
    GameObject* duplicate=nullptr;
    GameObject* erase=nullptr;
    static int expand=0;
    ImGui::SetNextItemWidth(-82.f);
    if(ImGui::InputTextWithHint("##Filter","Search objects",filter.InputBuf,sizeof(filter.InputBuf)))filter.Build();
    if(ImGui::IsItemHovered())ImGui::SetTooltip("Search by object name");
    ImGui::SameLine();
    if(ImGui::SmallButton("Clear"))filter.Clear();
    ImGui::SameLine();
    if(ImGui::SmallButton("+")) ImGui::OpenPopup("Create");
    if(ImGui::BeginPopup("Create")){
        if(ImGui::MenuItem("Empty object")) m_pScene->AddEmptyGameObject();
        if(ImGui::MenuItem("Camera")) m_pScene->AddCamera();
        if(ImGui::MenuItem("Expand all"))expand=1;
        if(ImGui::MenuItem("Collapse all"))expand=-1;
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
    if(!filter.IsActive())for(auto* obj:objects)children[obj->Parent()].push_back(obj);
    std::unordered_set<GameObject*> ancestors;
    if(reveal)for(auto* a=current->Parent();a;a=a->Parent())ancestors.insert(a);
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
            if(expand) ImGui::SetNextItemOpen(expand>0);
            if(ancestors.count(obj))ImGui::SetNextItemOpen(true);
            open=ImGui::TreeNodeEx("##children",ImGuiTreeNodeFlags_NoTreePushOnOpen|ImGuiTreeNodeFlags_OpenOnArrow);
            ImGui::SameLine();
        }else {ImGui::Dummy({ImGui::GetFontSize(),1});ImGui::SameLine();}
        const auto a=ImGui::GetCursorScreenPos();
        const auto width=(std::max)(26.f,ImGui::GetContentRegionAvail().x-52.f*ImGui::GetFontSize()/15.f);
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
            if(ImGui::IsItemVisible()){
                auto* d=ImGui::GetWindowDrawList();
                Glyph::Draw(d,a,ImGui::GetFontSize(),obj->HasComponent<CameraComponent>()?Glyph::Camera:
                    obj->HasComponent<ModelComponent>()?Glyph::Cube:Glyph::Document);
                d->PushClipRect(a,{a.x+width,a.y+ImGui::GetTextLineHeight()+4},true);
                d->AddText({a.x+ImGui::GetFontSize()+4,a.y},ImGui::GetColorU32(obj->Hidden()?ImGuiCol_TextDisabled:ImGuiCol_Text),title.c_str());
                d->PopClipRect();
            }
            if(current==obj && reveal)ImGui::SetScrollHereY(.5f);
            if(ImGui::IsItemHovered())ImGui::SetTooltip("%s\nDrag to parent   F2 rename   Ctrl add",title.c_str());
            if(!obj->locked && ImGui::BeginDragDropSource()){
                auto id=obj->ObjectId();
                ImGui::SetDragDropPayload("VANIR_OBJECT",&id,sizeof(id));
                ImGui::TextUnformatted(title.c_str());ImGui::EndDragDropSource();
            }
            receive(obj);
            if(ImGui::BeginPopupContextItem()){
                if(ImGui::MenuItem("Duplicate branch","Ctrl+D"))duplicate=obj;
                if(!obj->Parent() && !obj->locked && ImGui::BeginMenu("Folder")){
                    static char group[128]{};
                    ImGui::InputTextWithHint("##group","Folder name",group,sizeof(group));
                    if(ImGui::Button("Assign to selected roots")){
                        if(!m_pInspectorUI->Selected(obj))m_pInspectorUI->SetHighlightedGameObject(obj);
                        for(auto* member:m_pInspectorUI->Selection())if(!member->Parent() && !member->locked)member->folder=group;
                        ImGui::CloseCurrentPopup();
                    }
                    if(ImGui::MenuItem("Remove from folder"))obj->folder.clear();
                    ImGui::EndMenu();
                }
                if(!obj->locked && ImGui::MenuItem("Rename","F2"))rename(obj);
                if(obj->Parent() && ImGui::MenuItem("Detach")){
                    m_pInspectorUI->SetHighlightedGameObject(obj);
                    if(!m_pInspectorUI->Attach(nullptr))status="Cannot detach this transform.";
                }
                if(ImGui::MenuItem("Delete branch","Del",false,!obj->locked))erase=obj;
                ImGui::EndPopup();
            }
        }
        ImGui::SameLine();
        auto toggle=[](const char* id,bool& flag,bool lock){
            auto pos=ImGui::GetCursorScreenPos();
            const float s=ImGui::GetFontSize()/15.f;
            if(ImGui::InvisibleButton(id,{19*s,18*s}))flag=!flag;
            auto* painter=ImGui::GetWindowDrawList();
            pos.x+=9*(s-1);pos.y+=9*(s-1);
            const auto ink=ImGui::IsItemHovered()?IM_COL32_WHITE:flag?IM_COL32(255,185,77,255):IM_COL32(149,166,187,255);
            if(lock){
                painter->AddRect({pos.x+5,pos.y+8},{pos.x+14,pos.y+15},ink,1,0,1.4f);
                painter->PathArcTo({pos.x+9.5f,pos.y+7},3.5f,3.14159f,flag?6.28318f:5.7f,12);
                painter->PathStroke(ink,0,1.5f);
            }else{
                painter->AddQuad({pos.x+1,pos.y+9},{pos.x+9,pos.y+4},{pos.x+17,pos.y+9},{pos.x+9,pos.y+14},ink,1.4f);
                painter->AddCircleFilled({pos.x+9,pos.y+9},2,ink);
                if(flag)painter->AddLine({pos.x+2,pos.y+2},{pos.x+16,pos.y+16},ink,2);
            }
            if(ImGui::IsItemHovered())ImGui::SetTooltip("%s",lock?"Lock or unlock editing":"Toggle branch visibility");
        };
        toggle("visibility",obj->hidden,false);
        ImGui::SameLine();toggle("lock",obj->locked,true);
        if(open){ImGui::Indent();for(auto* child:children.at(obj))row(child);ImGui::Unindent();}
        ImGui::PopID();
    };
    if(filter.IsActive()){for(auto* obj:objects)row(obj);}
    else if(children.count(nullptr)){
        std::map<std::string,std::vector<GameObject*>> folders;
        for(auto* obj:children.at(nullptr))folders[obj->folder].push_back(obj);
        for(auto& group:folders){
            if(group.first.empty()){for(auto* obj:group.second)row(obj);continue;}
            if(expand) ImGui::SetNextItemOpen(expand>0);
            if(reveal){
                auto* root=current;
                while(root->Parent())root=root->Parent();
                if(root->folder==group.first)ImGui::SetNextItemOpen(true);
            }
            if(ImGui::TreeNodeEx(group.first.c_str(),ImGuiTreeNodeFlags_DefaultOpen,"%s",group.first.c_str())){
                for(auto* obj:group.second)row(obj);
                ImGui::TreePop();
            }
        }
    }
    expand=0;
    if(erase && m_pInspectorUI->History().Erase({erase}))m_pInspectorUI->SetHighlightedGameObject(nullptr);
    if(!ImGui::GetIO().WantTextInput && ImGui::GetIO().KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_D,false))duplicate=m_pInspectorUI->GetHighlightedCameraGameobject();
    if(duplicate){
        auto* copy=SceneSerializer{}.DuplicateBranch(*m_pScene,duplicate);
        if(copy)m_pInspectorUI->SetHighlightedGameObject(copy);
        status=copy?"":"This branch could not be copied.";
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
