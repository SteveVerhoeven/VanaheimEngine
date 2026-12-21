#include "VanirPCH.h"
#include "Blockout.h"
#include "Shortcuts.h"
#include "PanelTools.h"
#include "HierarchyUI.h"
#include "EditorHistory.h"
#include "ComponentRegistry.h"
#include "PhysicsFixture.h"
#include "RecoveryCourse.h"
#include "RelayRun.h"
#include "Scene.h"
#include "Vanir.h"
#include "Glyph.h"
#include <algorithm>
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
    static int kind=0;
    const bool filters=PanelTools::Fold("Show or hide hierarchy filters",editorLayout.hierarchy);
    ImGui::SameLine();
    if(filters){
        ImGui::SetNextItemWidth((std::max)(45.f,ImGui::GetContentRegionAvail().x-ImGui::GetFontSize()*8.9f));
        if(ImGui::InputTextWithHint("##Filter","Search objects",filter.InputBuf,sizeof(filter.InputBuf)))filter.Build();
        if(ImGui::IsItemHovered())ImGui::SetTooltip("Search by object name");
        ImGui::SameLine();
        if(ImGui::SmallButton("Clear"))filter.Clear();
        ImGui::SameLine();
    }else{
        ImGui::TextDisabled(filter.IsActive()?"Filtered":"Objects");
        ImGui::SameLine();
        if(filter.IsActive()){
            if(ImGui::SmallButton("Clear"))filter.Clear();
            ImGui::SameLine();
        }
    }
    if(ControlHelp::Small("+","Add an object to the hierarchy")) ImGui::OpenPopup("Create");
    ImGui::SameLine();
    if(ImGui::SmallButton(kind?"Type *":"Type"))ImGui::OpenPopup("Component filter");
    ControlHelp::Describe("Filter objects by component type");
    if(ImGui::BeginPopup("Component filter")){
        const char* labels[]={"All objects","Mesh","Camera","Terrain generator","Empty","Light"};
        for(int i=0;i<6;i++)if(ImGui::Selectable(labels[i],i==kind))kind=i;
        int i=6;
        Components::Visit([&](const auto& schema){
            ImGui::PushID(schema.key);
            if(ImGui::Selectable(schema.name,i==kind))kind=i;
            ImGui::PopID();
            ++i;
        });
        ImGui::EndPopup();
    }
    static bool favourites=false;
    if(ControlHelp::Smoke() && ImGui::GetFrameCount()>=80)
        favourites=ImGui::GetFrameCount()<=83;
    ImGui::Checkbox("Favourites only",&favourites);
    ControlHelp::Describe("Right-click an object to bookmark it in this scene");
    const bool searching=filter.IsActive() || kind!=0 || favourites;
    static std::string status;
    if(ImGui::BeginPopup("Create")){
        if(ImGui::MenuItem("Empty object")) m_pScene->AddEmptyGameObject();
        if(ImGui::MenuItem("Camera")) m_pScene->AddCamera();
        if(ImGui::BeginMenu("Lights")){
            for(const auto& item:Components::registry){
                if(item.kind==Components::Kind::Camera || !ImGui::MenuItem(item.name))continue;
                DirectX::XMFLOAT3 position{};
                if(auto* camera=m_pScene->GetSceneCamera()){
                    if(auto* eye=camera->GetComponent<TransformComponent>()){
                        const auto origin=eye->GetPosition(),forward=eye->GetForward();
                        position={origin.x+5.f*forward.x,origin.y+5.f*forward.y,origin.z+5.f*forward.z};
                    }
                }
                auto& history=m_pInspectorUI->History();
                GameObject* light=nullptr;
                const auto label=std::string("Create ")+item.name;
                try{
                    history.Group(label.c_str(),[&]{light=m_pScene->AddLight(item.kind,position);});
                    if(light){
                        filter.Clear();kind=0;favourites=false;
                        m_pInspectorUI->SetHighlightedGameObject(light);
                        status.clear();
                    }else status="Could not create light.";
                }catch(const std::exception& ex){status=ex.what();}
            }
            ImGui::EndMenu();
        }
        if(ImGui::MenuItem("Primitives..."))Blockout::open=true;
        const bool hasPlayer=std::any_of(objects.begin(),objects.end(),[](const auto* obj){
            const auto* part=Components::controller.Find(*obj);
            return part && part->enabled && !obj->GetToBeRemoved();
        });
        auto course=[&](const char* title,const char* label,auto build){
            if(!ImGui::MenuItem(title,nullptr,false,!hasPlayer))return;
            const auto origin=m_pScene->GetSceneCamera()->GetComponent<TransformComponent>()->GetPosition();
            auto& history=m_pInspectorUI->History();
            history.Commit();
            try{
                auto* start=build(*m_pScene,{origin.x,origin.y-1.6f,origin.z});
                m_pInspectorUI->SetHighlightedGameObject(start);
                history.Label(label);
                history.Commit();
                status.clear();
            }catch(const std::exception& ex){status=ex.what();}
        };
        course("Relay run","Create relay run",AddRelayRun);
        course("Interaction bay","Create interaction bay",AddInteractionBay);
        course("Recovery course","Create recovery course",AddRecoveryCourse);
        if(ImGui::MenuItem("Player movement course",nullptr,false,!hasPlayer)){
            const auto origin=m_pScene->GetSceneCamera()->GetComponent<TransformComponent>()->GetPosition();
            auto& history=m_pInspectorUI->History();
            history.Commit();
            auto* start=AddMovementCourse(*m_pScene,{origin.x,origin.y-1.6f,origin.z});
            m_pInspectorUI->SetHighlightedGameObject(start);
            history.Label("Create player movement course");
            history.Commit();
        }
        if(ImGui::MenuItem("Physics drop test")){
            auto* eye=m_pScene->GetSceneCamera()->GetComponent<TransformComponent>();
            const auto origin=eye->GetPosition(),forward=eye->GetForward();
            auto& history=m_pInspectorUI->History();
            history.Commit();
            auto* sphere=AddPhysicsDrop(*m_pScene,{origin.x+forward.x*10.f,origin.y+forward.y*10.f,origin.z+forward.z*10.f});
            m_pInspectorUI->SetHighlightedGameObject(sphere);
            history.Label("Create physics drop test");
            history.Commit();
        }
        if(ImGui::MenuItem("Expand all"))expand=1;
        if(ImGui::MenuItem("Collapse all"))expand=-1;
        ImGui::EndPopup();
    }
    auto receive=[&](GameObject* target){
        if(!ImGui::BeginDragDropTarget()) return;
        if(auto* data=ImGui::AcceptDragDropPayload("VANIR_OBJECT")){
            auto id=*static_cast<const GameObject::Id*>(data->Data);
            for(auto* obj:objects) if(obj->ObjectId()==id){
                if(!m_pInspectorUI->Selected(obj))m_pInspectorUI->SetHighlightedGameObject(obj);
                status=m_pInspectorUI->History().Attach(m_pInspectorUI->Selection(),target,target && ImGui::GetIO().KeyCtrl)?"":"Cannot attach. Check locks, cycles or incompatible scales.";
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
    if(!searching)for(auto* obj:objects)children[obj->Parent()].push_back(obj);
    std::unordered_set<GameObject*> ancestors;
    if(reveal)for(auto* a=current->Parent();a;a=a->Parent())ancestors.insert(a);
    static GameObject::Id edit=0;
    static char buffer[256]{};
    static bool focus=false;
    auto rename=[](GameObject* obj){
        edit=obj->ObjectId();focus=true;
        strncpy_s(buffer,sizeof(buffer),obj->GetComponent<NameComponent>()->GetName().c_str(),_TRUNCATE);
    };
    if(current && !current->locked && !ImGui::GetIO().WantTextInput && Shortcuts::Hit(Shortcuts::Rename)) rename(current);
    std::function<void(GameObject*)> row=[&](GameObject* obj){
        auto* name=obj->GetComponent<NameComponent>();
        if(!name)return;
        auto title=name->GetName();
        if(favourites && !obj->favourite)return;
        if(title.empty())title="Unnamed";
        if(!filter.PassFilter(title.c_str()))return;
        if(obj->favourite)title="* "+title;
        if(kind==1 && !obj->HasComponent<ModelComponent>())return;
        if(kind==2 && !obj->HasComponent<CameraComponent>())return;
        if(kind==3 && !obj->HasComponent<TerrainGeneratorComponent>())return;
        if(kind==5 && !obj->HasComponent<LightComponent>())return;
        if(kind==4 || kind>=6){
            int index=6;
            bool matched=false;
            Components::Visit([&](const auto& schema){
                if((kind==4 || kind==index) && schema.Find(*obj))matched=true;
                ++index;
            });
            if(matched!=(kind!=4))return;
        }
        if(kind==4 && (obj->HasComponent<LightComponent>() || obj->HasComponent<ModelComponent>() || obj->HasComponent<CameraComponent>() || obj->HasComponent<TerrainGeneratorComponent>()))return;
        ImGui::PushID(obj);
        const bool branch=!searching && children.count(obj)!=0;
        bool open=false;
        if(branch){
            if(expand) ImGui::SetNextItemOpen(expand>0);
            if(ancestors.count(obj))ImGui::SetNextItemOpen(true);
            open=ImGui::TreeNodeEx("##children",ImGuiTreeNodeFlags_NoTreePushOnOpen|ImGuiTreeNodeFlags_OpenOnArrow);
            ImGui::SameLine();
        }else {ImGui::Dummy({ImGui::GetFontSize(),1});ImGui::SameLine();}
        const auto a=ImGui::GetCursorScreenPos();
        const auto width=(std::max)(26.f,ImGui::GetContentRegionAvail().x-52.f*ImGui::GetFontSize()/15.f);
        if(obj->locked && edit==obj->ObjectId())edit=0;
        if(edit==obj->ObjectId()){
            if(focus){ImGui::SetKeyboardFocusHere();focus=false;}
            ImGui::SetNextItemWidth(width);
            if(ImGui::InputText("##rename",buffer,sizeof(buffer),ImGuiInputTextFlags_EnterReturnsTrue)){
                if(buffer[0]) name->SetName(std::string(buffer));
                edit=0;
            }else if(ImGui::IsItemDeactivated())edit=0;
        }else{
            ImGui::PushStyleColor(ImGuiCol_Header,ImGui::GetStyleColorVec4(ImGuiCol_HeaderActive));
            if(ImGui::Selectable("##object",m_pInspectorUI->Selected(obj),0,{width,ImGui::GetFontSize()+3}))
                m_pInspectorUI->Select(obj,ImGui::GetIO().KeyCtrl || ImGui::GetIO().KeyShift);
            ImGui::PopStyleColor();
            if(ImGui::IsItemVisible()){
                auto* d=ImGui::GetWindowDrawList();
                Glyph::Draw(d,a,ImGui::GetFontSize(),obj->HasComponent<LightComponent>()?Glyph::Lamp:obj->HasComponent<CameraComponent>()?Glyph::Camera:
                    obj->HasComponent<ModelComponent>()?Glyph::Cube:Glyph::Document);
                d->PushClipRect(a,{a.x+width,a.y+ImGui::GetTextLineHeight()+4},true);
                d->AddText({a.x+ImGui::GetFontSize()+4,a.y},ImGui::GetColorU32(obj->Hidden()?ImGuiCol_TextDisabled:ImGuiCol_Text),title.c_str());
                d->PopClipRect();
            }
            if(current==obj && reveal)ImGui::SetScrollHereY(.5f);
            if(ImGui::IsItemHovered())ImGui::SetTooltip("%s\nDrag to parent   %s rename   Ctrl add",title.c_str(),Shortcuts::Key(Shortcuts::Rename));
            if(!obj->locked && ImGui::BeginDragDropSource()){
                auto id=obj->ObjectId();
                ImGui::SetDragDropPayload("VANIR_OBJECT",&id,sizeof(id));
                ImGui::TextUnformatted(title.c_str());
                ImGui::TextDisabled(ImGui::GetIO().KeyCtrl?"Insert before row":"Parent under row  /  Ctrl to reorder");
                ImGui::EndDragDropSource();
            }
            receive(obj);
            if(ImGui::BeginPopupContextItem()){
                if(ImGui::MenuItem(obj->hidden?"Show selection in editor":"Hide selection in editor")){
                    if(!m_pInspectorUI->Selected(obj))m_pInspectorUI->SetHighlightedGameObject(obj);
                    m_pInspectorUI->History().SetHidden(m_pInspectorUI->Selection(),!obj->hidden);
                }
                if(ImGui::MenuItem(obj->favourite?"Remove favourite":"Add favourite"))
                    m_pInspectorUI->History().ToggleFavourite(obj->ObjectId());
                if(ImGui::MenuItem(obj->locked?"Unlock branch":"Lock branch")){
                    m_pInspectorUI->History().SetLock(obj,!obj->locked,true);
                }
                if(ImGui::MenuItem("Duplicate branch",Shortcuts::Key(Shortcuts::Duplicate)))duplicate=obj;
                if(!obj->Parent() && !obj->locked && ImGui::BeginMenu("Folder")){
                    static char group[128]{};
                    ImGui::InputTextWithHint("##group","Group/Subgroup",group,sizeof(group));
                    if(ImGui::Button("Assign to selected roots")){
                        if(!m_pInspectorUI->Selected(obj))m_pInspectorUI->SetHighlightedGameObject(obj);
                        if(m_pInspectorUI->History().SetFolder(m_pInspectorUI->Selection(),group)){
                            status.clear();
                            ImGui::CloseCurrentPopup();
                        }else status="Use up to 16 non-empty folder names separated by /.";
                    }
                    if(ImGui::MenuItem("Remove from folder"))m_pInspectorUI->History().SetFolder({obj},"");
                    ImGui::EndMenu();
                }
                if(!obj->locked && ImGui::MenuItem("Rename",Shortcuts::Key(Shortcuts::Rename)))rename(obj);
                if(obj->Parent() && ImGui::MenuItem("Detach")){
                    m_pInspectorUI->SetHighlightedGameObject(obj);
                    if(!m_pInspectorUI->Attach(nullptr))status="Cannot detach this transform.";
                }
                if(ImGui::MenuItem("Delete branch",Shortcuts::Key(Shortcuts::Remove),false,!obj->locked))erase=obj;
                ImGui::EndPopup();
            }
        }
        ImGui::SameLine();
        auto toggle=[&](const char* id,bool& flag,bool lock){
            auto pos=ImGui::GetCursorScreenPos();
            const float s=ImGui::GetFontSize()/15.f;
            if(ImGui::InvisibleButton(id,{19*s,18*s})){
                if(lock)m_pInspectorUI->History().SetLock(obj,!flag,false);
                else m_pInspectorUI->History().SetHidden({obj},!flag);
            }
            auto* painter=ImGui::GetWindowDrawList();
            if(!ImGui::IsItemVisible())return;
            auto at=[&](float x,float y){return ImVec2{pos.x+x*s,pos.y+y*s};};
            const auto ink=ImGui::IsItemHovered()?IM_COL32_WHITE:flag?IM_COL32(255,185,77,255):IM_COL32(149,166,187,255);
            if(lock){
                painter->AddRect(at(5,8),at(14,15),ink,1,0,1.4f);
                painter->PathArcTo(at(9.5f,7),3.5f*s,3.14159f,flag?6.28318f:5.7f,12);
                painter->PathStroke(ink,0,1.5f);
            }else{
                painter->AddQuad(at(1,9),at(9,4),at(17,9),at(9,14),ink,1.4f);
                painter->AddCircleFilled(at(9,9),2*s,ink);
                if(flag)painter->AddLine(at(2,2),at(16,16),ink,2);
            }
            ControlHelp::Describe(lock?(flag?"Unlock editing":"Lock editing"):(flag?"Show branch":"Hide branch"));
        };
        toggle("visibility",obj->hidden,false);
        ImGui::SameLine();toggle("lock",obj->locked,true);
        if(open){ImGui::Indent();for(auto* child:children.at(obj))row(child);ImGui::Unindent();}
        ImGui::PopID();
    };
    if(searching){for(auto* obj:objects)row(obj);}
    else if(children.count(nullptr)){
        struct Folder {
            std::map<std::string,Folder> children;
            std::vector<GameObject*> items;
            bool disclose=false;
        } root;
        auto* focusRoot=current;
        while(focusRoot && focusRoot->Parent())focusRoot=focusRoot->Parent();
        for(auto* obj:children.at(nullptr)){
            auto* node=&root;
            size_t start=0;
            for(int depth=0;depth<16 && start<obj->folder.size();++depth){
                auto end=depth==15?std::string::npos:obj->folder.find('/',start);
                auto part=obj->folder.substr(start,end-start);
                if(!part.empty()){
                    node=&node->children[part];
                    if(reveal && focusRoot==obj)node->disclose=true;
                }
                if(end==std::string::npos)break;
                start=end+1;
            }
            node->items.push_back(obj);
        }
        std::function<void(Folder&)> drawFolder=[&](Folder& folder){
            for(auto* item:folder.items)row(item);
            for(auto& child:folder.children){
                if(expand || child.second.disclose)ImGui::SetNextItemOpen(expand>0 || child.second.disclose);
                if(ImGui::TreeNodeEx(child.first.c_str(),ImGuiTreeNodeFlags_DefaultOpen,"%s",child.first.c_str())){
                    drawFolder(child.second);
                    ImGui::TreePop();
                }
            }
        };
        drawFolder(root);
    }
    expand=0;
    if(erase && m_pInspectorUI->History().Erase({erase}))m_pInspectorUI->SetHighlightedGameObject(nullptr);
    if(Shortcuts::Hit(Shortcuts::Duplicate))duplicate=m_pInspectorUI->GetHighlightedCameraGameobject();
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
