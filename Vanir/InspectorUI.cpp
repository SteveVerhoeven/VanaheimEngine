#include "VanirPCH.h"
#include "CameraTools.h"
#include "InspectorUI.h"
#include "EditorHistory.h"
#include "ComponentBrowser.h"
#include "PanelTools.h"
#include <Material_Basic.h>
#include <algorithm>

#include "Window.h"
#include "Mesh.h"

InspectorUI::InspectorUI()
		   : UI("Inspector")
		   , m_pGameObject(nullptr)
           , m_history(std::make_unique<EditorHistory>())
{}
InspectorUI::~InspectorUI()
{}

void InspectorUI::SetHighlightedGameObject(GameObject* pGameObject)
{
	m_others.clear();
    if (m_pGameObject == pGameObject && !m_life.expired()) return;
    m_life=pGameObject?pGameObject->Lifetime():std::weak_ptr<int>{};
    m_reveal=true;
    if(pGameObject && ImGui::GetCurrentContext() && ImGui::FindWindowByName("Inspector")){
        ActivateUI();
        ImGui::SetWindowFocus("Inspector");
    }
    m_pGameObject = pGameObject;
}

bool InspectorUI::CanRemove(CameraComponent* camera) const
{
    return !camera->GetIsMainCamera();
}

void InspectorUI::MoveGroup(const DirectX::XMFLOAT3& value)
{
    using namespace DirectX;
    auto* active=m_pGameObject->GetComponent<TransformComponent>();
    auto delta=XMVectorSubtract(XMLoadFloat3(&value),XMLoadFloat3(&active->GetPosition()));
    if(auto* parent=m_pGameObject->Parent())delta=XMVector3TransformNormal(delta,parent->GetComponent<TransformComponent>()->WorldNow());
    for(auto* obj:Selection()){
        if(obj->locked)continue;
        bool inherited=false;
        for(auto* a=obj->Parent();a;a=a->Parent())if(Selected(a) && !a->locked)inherited=true;
        if(inherited)continue;
        if(obj==m_pGameObject){active->Translate(value);continue;}
        auto* t=obj->GetComponent<TransformComponent>();
        auto local=delta;
        if(auto* parent=obj->Parent()){
            auto basis=parent->GetComponent<TransformComponent>()->WorldNow();
            if(std::abs(XMVectorGetX(XMMatrixDeterminant(basis)))<1.e-8f)continue;
            local=XMVector3TransformNormal(delta,XMMatrixInverse(nullptr,basis));
        }
        t->Translate(XMVectorAdd(XMLoadFloat3(&t->GetPosition()),local));
    }
}

std::vector<GameObject*> InspectorUI::Selection() const
{
    std::vector<GameObject*> result;
    if(auto* obj=GetHighlightedCameraGameobject()){
        result.push_back(obj);
        for(auto& entry:m_others) if(!entry.life.expired()) result.push_back(entry.object);
    }
    return result;
}
InspectorUI::MeshSelection InspectorUI::SelectedMeshes() const
{
    MeshSelection meshes;
    for(auto* obj:Selection()){
        if(!obj->HasComponent<ModelComponent>()) continue;
        if(obj->locked){++meshes.locked;continue;}
        auto* renderer=obj->GetComponent<RenderComponent>();
        meshes.editable.push_back(renderer);
        if(renderer->GetCanRenderComponent()) ++meshes.enabled;
    }
    return meshes;
}

void InspectorUI::SetMeshRendering(bool enabled)
{
    const auto meshes=SelectedMeshes();
    if(meshes.editable.empty())return;
    History().Commit();
    for(auto* renderer:meshes.editable)renderer->SetCanRenderComponent(enabled);
    History().Label(enabled?"Enable mesh rendering":"Disable mesh rendering");
    History().Commit();
}

void InspectorUI::EditGroup(const DirectX::XMFLOAT3& offset,bool render)
{
    auto* active=GetHighlightedCameraGameobject();
    if(!active || active->locked || Selection().size()<2)return;
    const auto p=active->GetComponent<TransformComponent>()->GetPosition();
    History().Group("Offset selection and set mesh rendering",[&]{
        MoveGroup({p.x+offset.x,p.y+offset.y,p.z+offset.z});
        SetMeshRendering(render);
    });
}

bool InspectorUI::Selected(GameObject* obj) const
{
    if(obj==GetHighlightedCameraGameobject()) return true;
    for(auto& entry:m_others) if(!entry.life.expired() && entry.object==obj) return true;
    return false;
}
void InspectorUI::Select(GameObject* obj,bool extend)
{
    auto list=Selection();
    if(!extend || !obj || list.empty()){ SetHighlightedGameObject(obj);return; }
    auto it=std::find(list.begin(),list.end(),obj);
    if(it!=list.end()) list.erase(it);else list.insert(list.begin(),obj);
    SetHighlightedGameObject(list.empty()?nullptr:list.front());
    for(size_t i=1;i<list.size();++i)m_others.push_back({list[i],list[i]->Lifetime()});
}
bool InspectorUI::Attach(GameObject* target)
{
    return History().Attach(Selection(),target);
}
void InspectorUI::RecordTransform(){History().Label("Transform");}
bool InspectorUI::CanRestore(bool redo) const {return History().Can(redo);}
void InspectorUI::Restore(bool redo){ History().Restore(redo); }

void InspectorUI::Initialize(const Vanir& /*vEditor*/)
{}
void InspectorUI::Update()
{
}
void InspectorUI::FixedUpdate()
{
}
void InspectorUI::ShowWindow()
{
	if (!m_RenderUI)
		return;

	ImGuiWindowFlags window_flags{};
	BeginWindowBase(window_flags);
	Draw();
	EndWindowBase();
}

void InspectorUI::Draw()
{
	if(m_reveal){for(auto& preview:m_previews)preview.reset();ImGui::SetScrollY(0.f);m_reveal=false;}
    const Ref selection{m_pGameObject,m_life};
    std::vector<Ref> extra;
    const bool pinned=!m_pin.life.expired();
    if(pinned){
        m_pGameObject=m_pin.object;m_life=m_pin.life;
        m_others.swap(extra);
    }
    if(m_life.expired()){
        ImGui::TextDisabled("NO SELECTION");
        ImGui::TextWrapped("Click an object in the viewport or choose a row in the hierarchy.");
        return;
    }
    if(ImGui::SmallButton(pinned?"Unpin":"Pin")){
        m_pin=pinned?Ref{}:Ref{m_pGameObject,m_life};
        m_reveal=true;
    }
    if(ImGui::IsItemHovered())ImGui::SetTooltip("Keep this object in the Inspector while selecting other objects");
    ImGui::SameLine();
    if(m_pGameObject->locked){
        if(ImGui::SmallButton("Unlock"))History().SetLock(m_pGameObject,false,false);
        ImGui::TextDisabled("Editing locked");
    }
    ImGui::BeginDisabled(m_pGameObject->locked);
    DrawComponents();
    ImGui::EndDisabled();
    // A locked primary object must not disable edits to other unlocked meshes.
    if(!m_life.expired())DrawMeshRendering();
    if(pinned){m_pGameObject=selection.object;m_life=selection.life;m_others.swap(extra);}
}

void InspectorUI::DrawMeshRendering()
{
    const auto meshes=SelectedMeshes();
    if(!meshes.editable.empty() || meshes.locked){
        DrawSingleComponent<RenderComponent>("Renderer", [this,&meshes](RenderComponent* renderer){
            bool render=meshes.editable.empty()?renderer->GetCanRenderComponent():
                meshes.enabled==int(meshes.editable.size());
            ImGui::BeginDisabled(meshes.editable.empty());
            ImGui::PushItemFlag(ImGuiItemFlags_MixedValue,meshes.Mixed());
            const bool changed=ImGui::Checkbox("Render mesh",&render);
            ImGui::PopItemFlag();
            if(ImGui::IsItemHovered())
                ImGui::SetTooltip("Affects colour and shadows. Mixed selection clicks enable all unlocked meshes.");
            ImGui::EndDisabled();
            if(changed)SetMeshRendering(render);
            if(meshes.editable.size()>1 || meshes.locked)
                ImGui::TextDisabled("%d of %d editable meshes on, %d locked",
                    changed?(render?int(meshes.editable.size()):0):meshes.enabled,int(meshes.editable.size()),meshes.locked);
        });
    }
}

namespace {
struct OfflineComponentGuide { const char* overview; const char* example; };

OfflineComponentGuide ComponentGuide(std::string_view key)
{
    if(key=="spin")return {"Spin advances only during Play; Degrees / second sets its direction and speed.",
        "Add Spin to an unlocked mesh, set Degrees / second to -90, then press F5."};
    if(key=="physics")return {"Static bodies stay put. Dynamic bodies fall; triggers overlap without pushing.",
        "Add Physics body to a scene-root primitive, enable Dynamic and press F5 above a static floor."};
    if(key=="player")return {"A scene should have one player controller. Its collider supplies movement against solid geometry.",
        "Open a copy of the Recovery course, press F5 and capture input by hovering the viewport."};
    if(key=="interaction")return {"Aiming at a solid, reachable collider lets the player interact. Solid walls can block reach.",
        "Put a Physics body and Interaction on a primitive; enter Play and interact while aiming at it."};
    if(key=="playerHealth")return {"Health lasts for one Play run; checkpoints store the last grounded player pose.",
        "Open a copy of the Recovery course to try damage, healing and checkpoints."};
    if(key=="effectZone")return {"Effect zones apply their configured effect on overlap, not on mesh contact alone.",
        "Inspect the damage and healing areas in a copy of the Recovery course."};
    if(key=="custom.character")return {"Character Behaviour moves in its parent-space direction only during Play.",
        "Add Character Behaviour to an unlocked object and inspect its motion in Play, then Stop."};
    return {"This component is registered by the project. Its editable fields appear above.",nullptr};
}
void DrawOfflineComponentGuide(std::string_view key)
{
    const auto guide=ComponentGuide(key);
    const int frame=ImGui::GetFrameCount();
    const bool probe=ControlHelp::Smoke() && (frame==22 || frame==23) && key=="custom.character";
    if(probe)ImGui::SetNextItemOpen(true,ImGuiCond_Always);
    if(ImGui::TreeNode("Component help (offline)")){
        ImGui::TextWrapped("%s",guide.overview);
        if(probe && ImGui::IsItemVisible())
            std::ofstream("smoke-session17-help.txt",std::ios::app)<<"VE-QOL-31 "<<key<<" offline help visible at frame "<<frame<<std::endl;
        if(guide.example)ImGui::TextWrapped("Try: %s",guide.example);
        ImGui::TreePop();
    }
}
}
void InspectorUI::DrawComponents()
{
    if(auto* name=m_pGameObject->GetComponent<NameComponent>()){
        char buffer[256]{};
        strncpy_s(buffer,sizeof(buffer),name->GetName().c_str(),_TRUNCATE);
        ImGui::SetNextItemWidth(-1);
        if(ImGui::InputText("##Name",buffer,sizeof(buffer))) name->SetName(std::string(buffer));
    }
    if(!m_others.empty()){
        const auto meshes=SelectedMeshes();
        ImGui::TextDisabled("%u selected / %u editable meshes",unsigned(Selection().size()),unsigned(meshes.editable.size()));
        if(ControlHelp::Smoke() && ImGui::GetFrameCount()>=76 && ImGui::GetFrameCount()<=79)
            ImGui::SetNextItemOpen(true);
        if(!meshes.editable.empty() && ImGui::TreeNode("Batch edit")){
            static float offset[3]{};
            static bool render=true;
            ImGui::DragFloat3("Offset",offset,.05f);
            ImGui::Checkbox("Render meshes",&render);
            if(ImGui::Button("Apply to selection")){
                EditGroup({offset[0],offset[1],offset[2]},render);
                offset[0]=offset[1]=offset[2]=0;
            }
            ImGui::TreePop();
        }
    }
    AddComponent();
    if(auto* pComponent=m_pGameObject->GetComponent<TransformComponent>();
       pComponent && PanelTools::Section("Transform",editorLayout.transform)){
        bool hasChanged=false;
        if(ImGui::SmallButton("Undo")){Restore(false);return;}
        ImGui::SameLine();
        if(ImGui::SmallButton("Redo")){Restore(true);return;}
        static bool linked=false,copied=false;
        static DirectX::XMFLOAT3 translation{},scale{};
        static DirectX::XMFLOAT4 rotation{};
        ImGui::SameLine();
        if(ImGui::SmallButton("..."))ImGui::OpenPopup("Transform actions");
        if(ImGui::BeginPopup("Transform actions")){
            if(ImGui::MenuItem("Copy local transform")){
                translation=pComponent->GetPosition();rotation=pComponent->GetLocalRotationRadians();scale=pComponent->GetScale();copied=true;
            }
            const bool paste=ImGui::MenuItem("Paste to selection",nullptr,false,copied);
            if(paste || ImGui::MenuItem("Reset selection")){
                History().Group(paste?"Paste transforms":"Reset transforms",[&]{
                    for(auto* obj:Selection())if(!obj->locked){
                        auto* t=obj->GetComponent<TransformComponent>();
                        t->Translate(paste?translation:DirectX::XMFLOAT3{});
                        t->SetLocalRotation(paste?rotation:DirectX::XMFLOAT4{0,0,0,1});
                        t->Scale(paste?scale:DirectX::XMFLOAT3{1,1,1});
                    }
                });
            }
            ImGui::Checkbox("Link scale axes",&linked);
            ImGui::Separator();
            ImGui::Checkbox("Custom gizmo pivot",&m_pGameObject->customPivot);
            if(m_pGameObject->customPivot){
                auto& v=m_pGameObject->editorPivot;
                float xyz[]={v.x,v.y,v.z};
                if(ImGui::DragFloat3("Local offset",xyz,.01f))v={xyz[0],xyz[1],xyz[2]};
                if(ImGui::SmallButton("Origin"))v={};
                if(auto* part=m_pGameObject->GetComponent<ModelComponent>())if(auto* mesh=part->GetMesh()){
                    ImGui::SameLine();if(ImGui::SmallButton("Bounds centre"))v=mesh->Bounds().Center;
                    ImGui::SameLine();if(ImGui::SmallButton("Base")){v=mesh->Bounds().Center;v.y-=mesh->Bounds().Extents.y;}
                }
            }
            if(Selection().size()>1){
                const char* labels[]={"Align world X","Align world Y","Align world Z"};
                for(int i=0;i<3;i++)if(ImGui::MenuItem(labels[i])){
                    RecordTransform();
                    using namespace DirectX;
                    XMFLOAT3 anchor;
                    XMStoreFloat3(&anchor,pComponent->WorldNow().r[3]);
                    for(auto* obj:Selection())if(obj!=m_pGameObject && !obj->locked){
                        auto* t=obj->GetComponent<TransformComponent>();
                        XMFLOAT3 world;
                        XMStoreFloat3(&world,t->WorldNow().r[3]);
                        if(i==0)world.x=anchor.x;
                        if(i==1)world.y=anchor.y;
                        if(i==2)world.z=anchor.z;
                        auto local=XMLoadFloat3(&world);
                        if(obj->Parent()){
                            auto basis=obj->Parent()->GetComponent<TransformComponent>()->WorldNow();
                            if(std::abs(XMVectorGetX(XMMatrixDeterminant(basis)))<1.e-8f)continue;
                            local=XMVector3TransformCoord(local,XMMatrixInverse(nullptr,basis));
                        }
                        t->Translate(local);
                    }
                }
            }
            ImGui::EndPopup();
        }
        auto fields=[this](const char* title,auto v,float step,int mode){
            float values[]={v.x,v.y,v.z};
            ImGui::PushID(title);
            ImGui::TextDisabled("%s",title);
            float width=(std::max)(16.f,(ImGui::GetContentRegionAvail().x-10)/3.f);
            const ImU32 colors[]={IM_COL32(232,89,82,255),IM_COL32(94,206,125,255),IM_COL32(78,159,252,255)};
            bool changed=false;
            for(int i=0;i<3;i++){
                if(i)ImGui::SameLine();
                ImGui::PushID(i);
                ImGui::SetNextItemWidth(width);
                const float before=values[i];
                bool edit=ImGui::DragFloat("##value",&values[i],step,0,0,"%.2f");
                auto a=ImGui::GetItemRectMin();
                ImGui::GetWindowDrawList()->AddLine({a.x+1,a.y+2},{a.x+1,ImGui::GetItemRectMax().y-2},colors[i],2);
                if(ImGui::IsItemHovered())ImGui::SetTooltip("%c   Ctrl-click to type, right-click to reset",'X'+i);
                if(ImGui::IsItemClicked(1)){values[i]=mode==2?1.f:0.f;edit=true;}
                if(edit){
                    changed=true;RecordTransform();
                    if(mode==0)MoveGroup({values[0],values[1],values[2]});
                    else for(auto* obj:Selection())if(!obj->locked){
                        auto* t=obj->GetComponent<TransformComponent>();
                        auto r=t->GetRotation(false);auto s=t->GetScale();
                        if(mode==1){
                            (i==0?r.x:i==1?r.y:r.z)+=values[i]-before;
                            t->Rotate(r.x,r.y,r.z);
                        }else{
                            if(linked && std::abs(before)>.00001f){
                                float factor=values[i]/before;
                                s.x*=factor;s.y*=factor;s.z*=factor;
                            }else (i==0?s.x:i==1?s.y:s.z)+=values[i]-before;
                            t->Scale(s);
                        }
                    }
                }
                ImGui::PopID();
            }
            ImGui::PopID();return changed;
        };
        hasChanged|=fields(m_pGameObject->Parent()?"Local location":"Location",pComponent->GetPosition(),.05f,0);
        hasChanged|=fields("Rotation (degrees)",pComponent->GetRotation(false),.5f,1);
        hasChanged|=fields(linked?"Scale (linked)":"Scale",pComponent->GetScale(),.01f,2);
        if (hasChanged)
		{
			if (m_pGameObject->HasComponent<CameraComponent>()) {

			Update_Flags flags{};
			flags |= Update_Flags::VIEW;
			flags |= Update_Flags::PROJECTION;
			flags |= Update_Flags::VIEWINVERSE;
			flags |= Update_Flags::VIEWPROJECTION;
			flags |= Update_Flags::VIEWPROJECTIONINVERSE;
			m_pGameObject->GetComponent<CameraComponent>()->SetUpdateFlags(flags);
		    }
        }
    }
    auto* playerPart=Components::controller.Find(*m_pGameObject);
    auto* physicsPart=Components::physicsBody.Find(*m_pGameObject);
    auto* meshPart=m_pGameObject->GetComponent<ModelComponent>();
    if((playerPart || physicsPart || meshPart || Components::interaction.Find(*m_pGameObject) ||
        Components::health.Find(*m_pGameObject) || Components::zone.Find(*m_pGameObject)) &&
        PanelTools::Section("Physics and gameplay",editorLayout.advice)){
        if(!(playerPart && playerPart->enabled)){
            if(physicsPart){
                const auto& s=physicsPart->settings;
                if(!s.enabled)ImGui::TextWrapped("Physics is disabled. This object cannot stop falling bodies.");
                else if(s.trigger)ImGui::TextWrapped("Trigger only. Objects can pass through this shape.");
                else if(s.mask==0)ImGui::TextWrapped("An empty collision mask prevents all contacts.");
                else ImGui::TextDisabled("%s collider  /  %s",s.movable?"Dynamic":"Static",
                    s.shape==Physics::Shape::Box?"Box":s.shape==Physics::Shape::Sphere?"Sphere":"Capsule");
            }
            if(auto* modelMesh=meshPart?meshPart->GetMesh():nullptr){
                if(!physicsPart)ImGui::TextWrapped("No collider. This mesh is visual only in Play.");
                const auto& bounds=modelMesh->Bounds();
                auto fit=[&](const char* label,bool floorPreset){
                    Physics::Settings next=physicsPart?physicsPart->settings:Physics::Settings{};
                    const auto& c=bounds.Center;
                    const auto& e=bounds.Extents;
                    const bool valid=Physics::FitBox(next,{c.x,c.y,c.z},{e.x,e.y,e.z},floorPreset);
                    ImGui::BeginDisabled(!valid);
                    if(ImGui::SmallButton(label)){
                        History().Commit();
                        if(!physicsPart && Components::physicsBody.Add(*m_pGameObject))
                            physicsPart=Components::physicsBody.Find(*m_pGameObject);
                        if(physicsPart)physicsPart->settings=next;
                        History().Label(label);
                        History().Commit();
                    }
                    if(ImGui::IsItemHovered())ImGui::SetTooltip("%s",floorPreset?
                        "Replace this object's physics with a static solid box. Restores default filters and material. Use Undo to restore.":
                        "Fit one local box to this mesh. Keeps existing body type and filters. Gaps will be solid.");
                    ImGui::EndDisabled();
                };
                fit("Fit box to mesh",false);
                fit("Make solid floor",true);
            }
        }
        if(auto* action=Components::interaction.Find(*m_pGameObject);action && action->settings.enabled){
            if(!physicsPart || !physicsPart->settings.enabled)ImGui::TextWrapped("Interaction needs an enabled Physics body.");
            else if(physicsPart->settings.trigger!=Gameplay::UsesTrigger(action->settings.action))
                ImGui::TextWrapped("Enable Trigger for pressure plates and finish zones only.");
            if(action->settings.action==Gameplay::Action::Finish)
                ImGui::TextWrapped("Give the finish and its pickups the same positive channel. Collect all of them and open any doors on this channel to finish.");
            ImGui::TextWrapped("Use F in Play with a player. Door channel 0 allows direct use. Link controls to doors with matching positive channels.");
        }
        if(auto* hp=Components::health.Find(*m_pGameObject);hp && hp->enabled){
            auto* motor=Components::controller.Find(*m_pGameObject);
            if(!motor || !motor->enabled)ImGui::TextWrapped("Enable a Player controller here to use Player health.");
        }
        if(auto* area=Components::zone.Find(*m_pGameObject);area && area->settings.enabled){
            if(!physicsPart || !physicsPart->settings.enabled || !physicsPart->settings.trigger ||
               physicsPart->settings.movable || !(physicsPart->settings.mask&1))
                ImGui::TextWrapped("Effect zones need a static Physics body with Trigger enabled and player mask bit 1.");
            ImGui::TextWrapped("Add Player health on the player. Repeat 0 applies once per entry. Checkpoints require ground contact.");
        }
    }
    static ImGuiTextFilter filter;
    filter.Draw("Properties",-ImGui::GetFontSize()*5.6f);
    if(ImGui::IsItemHovered())ImGui::SetTooltip("Filter component properties. Right-click a value to reset it.");
    auto field=[&](Components::Scalar spec,float& number){
        if(!filter.PassFilter(spec.name))return false;
        ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x*.52f);
        bool edit=ImGui::DragFloat(spec.name,&number,spec.step,spec.minimum,spec.maximum,"%.3f",ImGuiSliderFlags_AlwaysClamp);
        if(ImGui::IsItemClicked(1)){number=std::clamp(spec.initial,spec.minimum,spec.maximum);edit=true;}
        return edit && std::isfinite(number);
    };
    const auto selection=Selection();
    auto properties=[&](auto& part,const auto& fields){
        for(const auto& prop:fields){
            if((prop.visible && !prop.visible(part)) || !filter.PassFilter(prop.range.name))continue;
            float number=prop.get(part);
            bool edited=false;
            ImGui::PushID(prop.key);
            if(prop.toggle){
                bool value=number!=0.f;
                edited=ImGui::Checkbox(prop.range.name,&value);
                number=float(value);
                if(ImGui::IsItemClicked(1)){number=prop.range.initial;edited=true;}
            }else if(prop.choices || prop.integer){
                int value=static_cast<int>(number);
                ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x*.52f);
                if(prop.choices)edited=ImGui::Combo(prop.range.name,&value,prop.choices);
                else edited=ImGui::DragInt(prop.range.name,&value,1.f,static_cast<int>(prop.range.minimum),
                    static_cast<int>(prop.range.maximum),"%d",ImGuiSliderFlags_AlwaysClamp);
                number=static_cast<float>(value);
                if(ImGui::IsItemClicked(1)){number=prop.range.initial;edited=true;}
            }else edited=field(prop.range,number);
            ImGui::PopID();
            if(edited)for(auto* obj:selection)prop.Edit(*obj,number);
        }
    };
    if(!m_others.empty())ImGui::TextDisabled("Edits apply to matching unlocked components");
    static Components::Snapshot clipboard;
    Components::Visit([&](const auto& schema){
        auto* part=schema.Find(*m_pGameObject);
        if(!part)return;
        ImGui::PushID(schema.key);
        if(ControlHelp::Smoke() && ImGui::GetFrameCount()==21 && std::string_view(schema.key)=="custom.character")
            ImGui::SetScrollHereY(.06f);
        if(ControlHelp::Smoke() && ImGui::GetFrameCount()>=96 && ImGui::GetFrameCount()<=99 &&
            std::string_view(schema.key)=="spin")ImGui::SetScrollHereY(.25f);
        if(ImGui::CollapsingHeader(schema.name,ImGuiTreeNodeFlags_DefaultOpen)){
            DrawOfflineComponentGuide(schema.key);
            if(ControlHelp::Smoke() && ImGui::GetFrameCount()==22 && ImGui::IsItemVisible())
                std::ofstream("smoke-ui04.txt",std::ios::app)<<"Inspector "<<schema.key<<std::endl;
            properties(*part,schema.fields);
            if(ImGui::SmallButton("Copy"))clipboard=Components::Capture(schema,*part);
            ImGui::SameLine();
            ImGui::BeginDisabled(clipboard.type!=schema.key);
            const bool paste=ImGui::SmallButton("Paste");
            ImGui::EndDisabled();
            ImGui::SameLine();
            const bool remove=ImGui::SmallButton("Remove");
            if(paste)History().PasteProperties(schema,clipboard,selection);
            if(remove)History().Group("Remove component",[&]{
                for(auto* obj:selection)schema.Remove(*obj);
            });
        }
        ImGui::PopID();
    });
    auto* model = m_pGameObject->GetComponent<ModelComponent>();
    auto* surface = model ? dynamic_cast<Material_Basic*>(model->GetMaterial()) : nullptr;
    if(auto* animated=model?model->GetMesh():nullptr;animated && animated->Skin() &&
        ImGui::CollapsingHeader("Skeletal animation",ImGuiTreeNodeFlags_DefaultOpen)){
        const auto& state=*animated->Skin();
        const auto& clips=state.rig->clips;
        ImGui::TextDisabled("%u nodes  /  %u clips",static_cast<unsigned>(state.rig->bones.size()),
            static_cast<unsigned>(clips.size()));
        if(!clips.empty()){
            auto config=state.playback;
            bool edited=false;
            if(ImGui::BeginCombo("Clip",clips[config.clip].name.c_str())){
                for(int i=0;i<static_cast<int>(clips.size());++i){
                    ImGui::PushID(i);
                    if(ImGui::Selectable(clips[i].name.c_str(),config.clip==i)){
                        config.clip=i;config.start=0;edited=true;
                        if(i==config.response)config.response=-1;
                    }
                    ImGui::PopID();
                }
                ImGui::EndCombo();
            }
            const float length=clips[config.clip].duration;
            if(length>0)edited|=ImGui::SliderFloat("Start pose",&config.start,0.f,length,"%.2f s",ImGuiSliderFlags_AlwaysClamp);
            edited|=ImGui::SliderFloat("Playback speed",&config.speed,0.f,4.f,"%.2fx",ImGuiSliderFlags_AlwaysClamp);
            edited|=ImGui::Checkbox("Loop clip",&config.loop);
            if(clips.size()>1){
                if(ImGui::BeginCombo("Nearby clip",config.response<0?"Off":clips[config.response].name.c_str())){
                    if(ImGui::Selectable("Off",config.response<0)){config.response=-1;edited=true;}
                    for(int i=0;i<static_cast<int>(clips.size());++i){
                        if(i==config.clip || clips[i].duration<=0)continue;
                        ImGui::PushID(i);
                        if(ImGui::Selectable(clips[i].name.c_str(),config.response==i)){config.response=i;edited=true;}
                        ImGui::PopID();
                    }
                    ImGui::EndCombo();
                }
                if(config.response>=0){
                    edited|=ImGui::DragFloat("Enter radius",&config.radius,.05f,.1f,100.f,"%.2f m",ImGuiSliderFlags_AlwaysClamp);
                    edited|=ImGui::SliderFloat("Crossfade",&config.fade,0.f,3.f,"%.2f s",ImGuiSliderFlags_AlwaysClamp);
                    float percent=config.marker*100;
                    if(ImGui::SliderFloat("Event marker",&percent,1,100,"%.0f%%",ImGuiSliderFlags_AlwaysClamp)){
                        config.marker=percent/100;edited=true;
                    }
                    ImGui::TextWrapped("Returns to the base clip beyond %.2f m. Marker events appear in Play.",config.radius*1.125f);
                }
            }
            if(edited){History().Label("Animation playback");animated->SetPlayback(config);}
            ImGui::TextWrapped("Drag Start pose to preview. Choose Play to start.");
        }
    }
    if (surface && ImGui::CollapsingHeader("Surface", ImGuiTreeNodeFlags_DefaultOpen))
    {
        const auto& s = surface->GetSurface();
        float values[]={s.opacity,s.roughness,s.metallic,s.emission,s.weathering};
        static float saved[5]{};
        static bool copied=false;
        if(ImGui::SmallButton("Copy values")){std::copy_n(values,5,saved);copied=true;}
        ImGui::SameLine();ImGui::BeginDisabled(!copied);
        const bool paste=ImGui::SmallButton("Paste");
        ImGui::EndDisabled();
        for(int i=0;i<5;i++){
            if(paste)values[i]=saved[i];
            if(field(Components::surface[i],values[i]) || paste){
                for(auto* obj:Selection()){
                    if(obj->locked)continue;
                    auto* part=obj->GetComponent<ModelComponent>();
                    auto* mat=part?dynamic_cast<Material_Basic*>(part->GetMaterial()):nullptr;
                    if(!mat)continue;
                    const auto& base=mat->GetSurface();
                    switch(i){
                        case 0:mat->SetOpacity(values[i]);break;
                        case 1:mat->SetSurfaceProperties(values[i],base.metallic);break;
                        case 2:mat->SetSurfaceProperties(base.roughness,values[i]);break;
                        case 3:mat->SetEmission(values[i]);break;
                        case 4:mat->SetWeathering(values[i]);break;
                    }
                }
            }
        }
        if(ImGui::TreeNodeEx("Material preview",ImGuiTreeNodeFlags_DefaultOpen)){
            m_sphere=s.baseColor.empty()?nullptr:Texture::Acquire(s.baseColor,Texture::ColorSpace::SRGB);
            auto* texture=m_sphere?m_sphere->GetShaderResourceView():nullptr;
            const auto corner=ImGui::GetCursorScreenPos();
            const float size=(std::min)(ImGui::GetContentRegionAvail().x,ImGui::GetFontSize()*7.f);
            ImGui::Dummy({size,size});
            if(ImGui::IsItemVisible()){
                auto* draw=ImGui::GetWindowDrawList();
                draw->AddRectFilled(corner,{corner.x+size,corner.y+size},IM_COL32(19,23,29,255),4);
                if(texture)draw->PushTextureID(texture);
                constexpr int n=48;
                for(int y=0;y<n;y++)for(int x=0;x<n;x++){
                    const float u=(float(x)+.5f)/n,v=(float(y)+.5f)/n;
                    const float nx=2.1f*(u-.5f),ny=2.1f*(.5f-v);
                    float zz=1-nx*nx-ny*ny;
                    if(zz<=0)continue;
                    float z=std::sqrt(zz);
                    float lambert=(std::max)(0.f,-.48f*nx+.68f*ny+.55f*z);
                    float spec=std::pow((std::max)(0.f,-.27f*nx+.39f*ny+.88f*z),2.f+68.f*(1-s.roughness));
                    float value=.17f+lambert*(.73f-.38f*s.metallic)+spec*(.4f+.55f*s.metallic)+s.emission*.15f;
                    int c=int(255*(std::min)(1.f,value));
                    auto color=IM_COL32(c,c,c,int(255*s.opacity));
                    ImVec2 a{corner.x+size*float(x)/n,corner.y+size*float(y)/n};
                    ImVec2 b{a.x+size/n+.12f,a.y+size/n+.12f};
                    if(texture)draw->AddImage(texture,a,b,{u,v},{u,v},color);
                    else draw->AddRectFilled(a,b,color);
                }
                if(texture)draw->PopTextureID();
            }
            if(ImGui::IsItemHovered())ImGui::SetTooltip("Approximate base map, roughness, metallic, emission and opacity");
            ImGui::TreePop();
        }
        if (ImGui::TreeNode("Texture slots"))
        {
            auto slot=[&](const char* label,int index)
            {
                ImGui::PushID(index);
                auto pathValue=index==0?s.baseColor:index==1?s.metallicRoughness:s.normal;
                if(!pathValue.empty()){
                    auto texture=Texture::Acquire(pathValue,index==0?Texture::ColorSpace::SRGB:Texture::ColorSpace::Linear);
                    m_previews[index]=texture;
                    if(m_previews[index] && texture->GetShaderResourceView()){
                        ImGui::Image(texture->GetShaderResourceView(),{38,38});
                        ImGui::SameLine();
                    }
                }
                bool clear=ImGui::SmallButton("Clear");
                ImGui::SameLine();
                ImGui::Button(label);
                std::string source;
                if(ImGui::BeginDragDropTarget())
                {
                    if(auto* payload=ImGui::AcceptDragDropPayload("CONTENT_BROWSER_ITEM"))
                    {
                        auto path=std::filesystem::path("../Game/Assets")/static_cast<const wchar_t*>(payload->Data);
                        auto ext=path.extension();
                        if(ext==".bmp" || ext==".png" || ext==".jpg" || ext==".tga" || ext==".dds") source=path.generic_string();
                    }
                    ImGui::EndDragDropTarget();
                }
                if(clear || !source.empty())
                {
                    auto base=s.baseColor,mr=s.metallicRoughness,normal=s.normal;
                    (index==0?base:index==1?mr:normal)=source;
                    if(FAILED(surface->LoadPBRTextures(base,mr,normal))) ImGui::OpenPopup("Texture failed");
                }
                if(ImGui::BeginPopup("Texture failed")) { ImGui::TextUnformatted("Could not load map"); ImGui::EndPopup(); }
                ImGui::PopID();
            };
            slot("Drop albedo",0); slot("Drop rough / metal",1); slot("Drop normal",2);
            ImGui::TreePop();
        }
        if (!s.baseColor.empty()) ImGui::TextWrapped("Albedo  %s", s.baseColor.c_str());
        if (!s.metallicRoughness.empty()) ImGui::TextWrapped("Roughness / metal  %s", s.metallicRoughness.c_str());
        if (!s.normal.empty()) ImGui::TextWrapped("Normal  %s", s.normal.c_str());
    }
	DrawSingleComponent<LightComponent>("Light", [&](LightComponent* lamp){
        auto& current=lamp->data;
        ImGui::PushID("LightFields");
        auto each=[&](auto apply){
            for(auto* obj:Selection())if(!obj->locked)if(auto* other=obj->GetComponent<LightComponent>())apply(other->data);
        };

        ImGui::SetNextItemWidth(-1);
        int type=current.type;
        if(ImGui::Combo("##type",&type,"Point light\0Spot light\0Directional light\0"))each([&](LightProperties& d){d.type=type;});
        static LightProperties saved;
        static bool copied=false;
        if(ImGui::SmallButton("Copy")){saved=current;copied=true;}
        ImGui::SameLine();ImGui::BeginDisabled(!copied);
        if(ImGui::SmallButton("Paste"))each([](LightProperties& d){d=saved;});
        ImGui::EndDisabled();ImGui::SameLine();
        if(ImGui::SmallButton("Reset"))each([](LightProperties& d){
            int kind=d.type;d=LightProperties{};d.type=kind;if(kind==LightProperties::Directional)d.power=2.5f;
        });
        if(filter.PassFilter("Tint") && ImGui::ColorEdit3("Tint",&current.color.x,ImGuiColorEditFlags_NoInputs))
            each([&](LightProperties& d){d.color=current.color;});
        properties(*lamp,Components::illumination);
        ImGui::TextWrapped("One sun and eight local slots. Scene lamps reserve slots first.");
        ImGui::PopID();
    });
    DrawSingleComponent<CameraComponent>("Camera", [&](CameraComponent* camera){
        auto* scene=m_pGameObject->GetParentScene();
        auto* active=CameraTools::Active(*scene);
        ImGui::BeginDisabled(active && active->locked);
        if(ImGui::Button(camera->activeInGame?"Active  /  Clear":"Make active")){
            History().Commit();
            CameraTools::Activate(*scene,camera->activeInGame?nullptr:m_pGameObject);
            History().Label("Set active camera");
            History().Commit();
        }
        ImGui::EndDisabled();
        ControlHelp::Describe("Use this camera in Game view and as the starting view for Play");
        if(ImGui::Button("Align to editor view")){
            History().Commit();
            if(CameraTools::Align(*m_pGameObject,*scene->GetSceneCamera())){
                History().Label("Align camera");History().Commit();
            }else{History().message="Cannot align through a singular or sheared parent.";History().show=true;}
        }
        if(camera->OrthoHeight()>0){
            ImGui::Text("Ortho height %.2f",camera->OrthoHeight());
            if(ImGui::SmallButton("Perspective"))camera->SetOrthoHeight(0);
        }
        static float savedNear=0,savedFar=0,savedFov=0;
        if(ImGui::SmallButton("Copy lens")){
            savedNear=camera->GetNear();savedFar=camera->GetFar();savedFov=camera->GetFOV_Radians();
        }
        ImGui::SameLine();
        ImGui::BeginDisabled(savedNear<=0 || savedFar<=savedNear);
        if(ImGui::SmallButton("Paste lens")){
            for(auto* obj:selection)if(!obj->locked)if(auto* other=obj->GetComponent<CameraComponent>()){
                other->SetNear(savedNear);other->SetFar(savedFar);other->SetFOV(savedFov);
            }
        }
        ImGui::EndDisabled();
        properties(*camera,Components::lens);
    });
    DrawSingleComponent<TerrainGeneratorComponent>("Terrain Generator", [this](auto* pComponent)
	{
		bool rebuildLandscape{ false };

		ImGui::Spacing();
		ImGui::Text("Noise generator settings");

		int seed = static_cast<int>((std::min)(pComponent->GetSeed(), size_t{1000}));
		int octaves = static_cast<int>(std::clamp(pComponent->GetOctaves(), size_t{1}, size_t{8}));
		float lacunarity = pComponent->GetLacunarity();
		float scale = pComponent->GetScale();
		float persistence = pComponent->GetPersistence();
		const DirectX::XMINT2 mapSizeF2{ pComponent->GetMapsize() };
		int mapSize[] = { mapSizeF2.x, mapSizeF2.y };

		if (ImGui::DragInt("Seed", &seed, 1.f, 0, 1000, "%d", ImGuiSliderFlags_AlwaysClamp))
		{
			pComponent->SetSeed(seed);
			rebuildLandscape = true;
		}

		if (ImGui::DragInt("Octaves", &octaves, 1, 1, 8, "%d", ImGuiSliderFlags_AlwaysClamp))
		{
			pComponent->SetOctaves(octaves);
			rebuildLandscape = true;
		}

		if (ImGui::DragFloat("Lacunarity", &lacunarity, 0.1f, 1.f, 10.f))
		{
			pComponent->SetLacunarity(lacunarity);
			rebuildLandscape = true;
		}

		if (ImGui::DragFloat("Scale", &scale, 0.1f, 1.f, 50.f))
		{
			pComponent->SetScale(scale);
			rebuildLandscape = true;
		}

		if (ImGui::DragFloat("Persistence", &persistence, 0.001f, 0.f, 1.f))
		{
			pComponent->SetPersistence(persistence);
			rebuildLandscape = true;
		}

		if (DrawXMINT2Controlls("Mapsize", mapSize, 100.f, 0, 5, 400))
		{
			if (mapSize[0] != mapSizeF2.x)
				mapSize[1] = mapSize[0];
			if (mapSize[1] != mapSizeF2.y)
				mapSize[0] = mapSize[1];

			pComponent->SetMapsize({mapSize[0], mapSize[1]});
			rebuildLandscape = true;
		}

		if (ImGui::Button("GenerateTerrain"))
		{
			pComponent->GenerateTerrain(this);
		}

		if (rebuildLandscape)
			Notify(ObserverEvent::REBUILD_LANDSCAPE);
	});
}
void InspectorUI::AddComponent()
{
    const int frame=ControlHelp::Smoke()?ImGui::GetFrameCount():0;
    if(ImGui::Button("+ Add component",{-1,0}) || frame==17)
        ImGui::OpenPopup("Component browser");
    if(!ImGui::IsPopupOpen("Component browser"))return;
    if(frame)ImGui::SetNextWindowPos({286,53});
    const auto room=ImGui::GetMainViewport()->WorkSize;
    ImGui::SetNextWindowSize({(std::min)(365.f,room.x-12),(std::min)(445.f,room.y-12)});
    if(!ImGui::BeginPopup("Component browser"))return;
    static char query[128]{};
    static std::string error;
    if(ImGui::IsWindowAppearing()){
        query[0]=0;
        error.clear();
        if(!frame)ImGui::SetKeyboardFocusHere();
    }
    if(frame==19)strcpy_s(query,"character");
    ImGui::SetNextItemWidth(-1);
    ImGui::InputTextWithHint("##find","Search name, category or key",query,sizeof(query));
    if(!error.empty())ImGui::TextWrapped("%s",error.c_str());
    const auto objects=Selection();
    const auto& catalog=ComponentBrowser::Catalog();
    std::string_view group;
    int count=0;
    const ComponentBrowser::Entry* chosen=nullptr;
    ImGui::BeginChild("Results");
    for(const auto& item:catalog){
        if(!item.Matches(query))continue;
        if(group!=item.category){
            if(count)ImGui::Spacing();
            group=item.category;
            ImGui::TextColored(ImGui::GetStyleColorVec4(ImGuiCol_CheckMark),"%s",item.category);
        }
        ++count;
        const auto eligible=std::count_if(objects.begin(),objects.end(),
            [&](GameObject* o){return item.available(*o);});
        ImGui::PushID(item.key);
        ImGui::BeginDisabled(!eligible);
        const bool clicked=ImGui::Selectable(item.name,false,ImGuiSelectableFlags_DontClosePopups);
        if(eligible && (clicked || (!chosen && ImGui::IsKeyPressed(ImGuiKey_Enter,false))))chosen=&item;
        if(ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)){
            ImGui::SetTooltip("%s\n%d of %d eligible. Skips locked, removed or incompatible objects and duplicates.",
                item.key,int(eligible),int(objects.size()));
        }
        ImGui::EndDisabled();
        ImGui::PopID();
    }
    if(!count)ImGui::TextDisabled("No components match your search");
    ImGui::EndChild();
    if(frame>=18 && frame<=20)
        std::ofstream("smoke-ui03.txt",std::ios::app)<<frame<<" matches="<<count<<" query="<<query<<std::endl;
    if(chosen){
        try{
            History().Group("Add component",[&]{
                if(chosen->Attach(objects))ImGui::CloseCurrentPopup();
            });
        }catch(const std::exception& ex){error=std::string("Cannot add ")+chosen->name+". "+ex.what();}
        catch(...){error="Component initialization failed.";}
    }
    ImGui::EndPopup();
}

bool InspectorUI::DrawXMFlOAT2Controlls(const std::string& label, float* values, const float columnWidth, const float resetValue, const float min, const float max)
{
	ImGuiIO& io{ ImGui::GetIO() };
	ImFont* pBoldFont{ io.Fonts->Fonts[0] };

	ImGui::PushID(label.c_str());

	bool valueChanged{ false };
	ImGui::Columns(2);

	ImGui::SetColumnWidth(0, columnWidth);
	ImGui::Text(label.c_str());
	ImGui::NextColumn();

	ImGui::PushMultiItemsWidths(3, ImGui::CalcItemWidth());
	ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2{ 0, 0 });

	float lineHeight = GImGui->Font->FontSize + GImGui->Style.FramePadding.y * 2.f;
	ImVec2 buttonSize{ lineHeight + 3.f, lineHeight };


	/** X value - Begin */
	/** Buttoncolors */
	ImGui::PushStyleColor(ImGuiCol_Button, ImVec4{ 0.8f, 0.1f, 0.15f, 1.f });
	ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4{ 0.9f, 0.2f, 0.2f, 1.f });
	ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4{ 0.8f, 0.1f, 0.15f, 1.f });

	ImGui::PushFont(pBoldFont);
	if (ImGui::Button("X", buttonSize))
	{
		values[0] = resetValue;
		valueChanged = true;
	}
	ImGui::PopFont();

	ImGui::SameLine();
	if (ImGui::DragFloat("##X", &values[0], 0.1f, min, max))
		valueChanged = true;
	ImGui::PopItemWidth();
	ImGui::SameLine();
	ImGui::PopStyleColor(3);

	/** X value - End */
	/** Y value - Begin */
	/** Buttoncolors */
	ImGui::PushStyleColor(ImGuiCol_Button, ImVec4{ 0.2f, 0.7f, 0.2f, 1.f });
	ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4{ 0.3f, 0.8f, 0.3f, 1.f });
	ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4{ 0.2f, 0.7f, 0.2f, 1.f });

	ImGui::PushFont(pBoldFont);
	if (ImGui::Button("Y", buttonSize))
	{
		values[1] = resetValue;
		valueChanged = true;
	}
	ImGui::PopFont();

	ImGui::SameLine();
	if (ImGui::DragFloat("##Y", &values[1], 0.1f, min, max))
		valueChanged = true;
	ImGui::PopItemWidth();
	ImGui::SameLine();
	ImGui::PopStyleColor(3);
	/** Y value - End */

	ImGui::PopStyleVar();

	ImGui::Columns(1);

	ImGui::PopID();

	return valueChanged;
}
bool InspectorUI::DrawXMFlOAT3Controlls(const std::string& label, float* values, const float columnWidth, const float resetValue, const float min, const float max)
{
	ImGuiIO& io{ ImGui::GetIO() };
	ImFont* pBoldFont{ io.Fonts->Fonts[0] };

	ImGui::PushID(label.c_str());

	bool valueChanged{ false };
	ImGui::Columns(2);

	ImGui::SetColumnWidth(0, columnWidth);
	ImGui::Text(label.c_str());
	ImGui::NextColumn();

	ImGui::PushMultiItemsWidths(3, ImGui::CalcItemWidth());
	ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2{ 0, 0 });

	float lineHeight = GImGui->Font->FontSize + GImGui->Style.FramePadding.y * 2.f;
	ImVec2 buttonSize{ lineHeight + 3.f, lineHeight };


	/** X value - Begin */
	/** Buttoncolors */
	ImGui::PushStyleColor(ImGuiCol_Button, ImVec4{ 0.8f, 0.1f, 0.15f, 1.f });
	ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4{ 0.9f, 0.2f, 0.2f, 1.f });
	ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4{ 0.8f, 0.1f, 0.15f, 1.f });

	ImGui::PushFont(pBoldFont);
	if (ImGui::Button("X", buttonSize))
	{
		values[0] = resetValue;
		valueChanged = true;
	}
	ImGui::PopFont();

	ImGui::SameLine();
	if (ImGui::DragFloat("##X", &values[0], 0.1f, min, max))
		valueChanged = true;
	ImGui::PopItemWidth();
	ImGui::SameLine();
	ImGui::PopStyleColor(3);

	/** X value - End */
	/** Y value - Begin */
	/** Buttoncolors */
	ImGui::PushStyleColor(ImGuiCol_Button, ImVec4{ 0.2f, 0.7f, 0.2f, 1.f });
	ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4{ 0.3f, 0.8f, 0.3f, 1.f });
	ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4{ 0.2f, 0.7f, 0.2f, 1.f });

	ImGui::PushFont(pBoldFont);
	if (ImGui::Button("Y", buttonSize))
	{
		values[1] = resetValue;
		valueChanged = true;
	}
	ImGui::PopFont();

	ImGui::SameLine();
	if (ImGui::DragFloat("##Y", &values[1], 0.1f, min, max))
		valueChanged = true;
	ImGui::PopItemWidth();
	ImGui::SameLine();
	ImGui::PopStyleColor(3);

	/** Y value - End */
	/** Z value - Begin */
	/** Buttoncolors */
	ImGui::PushStyleColor(ImGuiCol_Button, ImVec4{ 0.1f, 0.25f, 0.8f, 1.f });
	ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4{ 0.2f, 0.35f, 0.9f, 1.f });
	ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4{ 0.1f, 0.25f, 0.8f, 1.f });

	ImGui::PushFont(pBoldFont);
	if (ImGui::Button("Z", buttonSize))
	{
		values[2] = resetValue;
		valueChanged = true;
	}
	ImGui::PopFont();

	ImGui::SameLine();
	if (ImGui::DragFloat("##Z", &values[2], 0.1f, min, max))
		valueChanged = true;
	ImGui::PopItemWidth();
	ImGui::PopStyleColor(3);
	/** Z value - End */

	ImGui::PopStyleVar();

	ImGui::Columns(1);

	ImGui::PopID();

	return valueChanged;
}
bool InspectorUI::DrawXMINT2Controlls(const std::string& label, int* values, const float columnWidth, const int resetValue, const int min, const int max)
{
	ImGuiIO& io{ ImGui::GetIO() };
	ImFont* pBoldFont{ io.Fonts->Fonts[0] };

	ImGui::PushID(label.c_str());

	bool valueChanged{ false };
	ImGui::Columns(2);

	ImGui::SetColumnWidth(0, columnWidth);
	ImGui::Text(label.c_str());
	ImGui::NextColumn();

	ImGui::PushMultiItemsWidths(3, ImGui::CalcItemWidth());
	ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2{ 0, 0 });

	float lineHeight = GImGui->Font->FontSize + GImGui->Style.FramePadding.y * 2.f;
	ImVec2 buttonSize{ lineHeight + 3.f, lineHeight };


	/** X value - Begin */
	/** Buttoncolors */
	ImGui::PushStyleColor(ImGuiCol_Button, ImVec4{ 0.8f, 0.1f, 0.15f, 1.f });
	ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4{ 0.9f, 0.2f, 0.2f, 1.f });
	ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4{ 0.8f, 0.1f, 0.15f, 1.f });

	ImGui::PushFont(pBoldFont);
	if (ImGui::Button("X", buttonSize))
	{
		values[0] = resetValue;
		valueChanged = true;
	}
	ImGui::PopFont();

	ImGui::SameLine();
	if (ImGui::DragInt("##X", &values[0], 1.f, min, max))
		valueChanged = true;
	ImGui::PopItemWidth();
	ImGui::SameLine();
	ImGui::PopStyleColor(3);

	/** X value - End */
	/** Y value - Begin */
	/** Buttoncolors */
	ImGui::PushStyleColor(ImGuiCol_Button, ImVec4{ 0.2f, 0.7f, 0.2f, 1.f });
	ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4{ 0.3f, 0.8f, 0.3f, 1.f });
	ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4{ 0.2f, 0.7f, 0.2f, 1.f });

	ImGui::PushFont(pBoldFont);
	if (ImGui::Button("Y", buttonSize))
	{
		values[1] = resetValue;
		valueChanged = true;
	}
	ImGui::PopFont();

	ImGui::SameLine();
	if (ImGui::DragInt("##Y", &values[1], 1.f, min, max))
		valueChanged = true;
	ImGui::PopItemWidth();
	ImGui::SameLine();
	ImGui::PopStyleColor(3);
	/** Y value - End */

	ImGui::PopStyleVar();

	ImGui::Columns(1);

	ImGui::PopID();

	return valueChanged;
}
bool InspectorUI::DrawXMINT3Controlls(const std::string& label, int* values, const float columnWidth, const int resetValue, const int min, const int max)
{
	ImGuiIO& io{ ImGui::GetIO() };
	ImFont* pBoldFont{ io.Fonts->Fonts[0] };

	ImGui::PushID(label.c_str());

	bool valueChanged{ false };
	ImGui::Columns(2);

	ImGui::SetColumnWidth(0, columnWidth);
	ImGui::Text(label.c_str());
	ImGui::NextColumn();

	ImGui::PushMultiItemsWidths(3, ImGui::CalcItemWidth());
	ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2{ 0, 0 });

	float lineHeight = GImGui->Font->FontSize + GImGui->Style.FramePadding.y * 2.f;
	ImVec2 buttonSize{ lineHeight + 3.f, lineHeight };


	/** X value - Begin */
	/** Buttoncolors */
	ImGui::PushStyleColor(ImGuiCol_Button, ImVec4{ 0.8f, 0.1f, 0.15f, 1.f });
	ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4{ 0.9f, 0.2f, 0.2f, 1.f });
	ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4{ 0.8f, 0.1f, 0.15f, 1.f });

	ImGui::PushFont(pBoldFont);
	if (ImGui::Button("X", buttonSize))
	{
		values[0] = resetValue;
		valueChanged = true;
	}
	ImGui::PopFont();

	ImGui::SameLine();
	if (ImGui::DragInt("##X", &values[0], 1.f, min, max))
		valueChanged = true;
	ImGui::PopItemWidth();
	ImGui::SameLine();
	ImGui::PopStyleColor(3);

	/** X value - End */
	/** Y value - Begin */
	/** Buttoncolors */
	ImGui::PushStyleColor(ImGuiCol_Button, ImVec4{ 0.2f, 0.7f, 0.2f, 1.f });
	ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4{ 0.3f, 0.8f, 0.3f, 1.f });
	ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4{ 0.2f, 0.7f, 0.2f, 1.f });

	ImGui::PushFont(pBoldFont);
	if (ImGui::Button("Y", buttonSize))
	{
		values[1] = resetValue;
		valueChanged = true;
	}
	ImGui::PopFont();

	ImGui::SameLine();
	if (ImGui::DragInt("##Y", &values[1], 1.f, min, max))
		valueChanged = true;
	ImGui::PopItemWidth();
	ImGui::SameLine();
	ImGui::PopStyleColor(3);

	/** Y value - End */
	/** Z value - Begin */
	/** Buttoncolors */
	ImGui::PushStyleColor(ImGuiCol_Button, ImVec4{ 0.1f, 0.25f, 0.8f, 1.f });
	ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4{ 0.2f, 0.35f, 0.9f, 1.f });
	ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4{ 0.1f, 0.25f, 0.8f, 1.f });

	ImGui::PushFont(pBoldFont);
	if (ImGui::Button("Z", buttonSize))
	{
		values[2] = resetValue;
		valueChanged = true;
	}
	ImGui::PopFont();

	ImGui::SameLine();
	if (ImGui::DragInt("##Z", &values[2], 1.f, min, max))
		valueChanged = true;
	ImGui::PopItemWidth();
	ImGui::PopStyleColor(3);
	/** Z value - End */

	ImGui::PopStyleVar();

	ImGui::Columns(1);

	ImGui::PopID();

	return valueChanged;
}
