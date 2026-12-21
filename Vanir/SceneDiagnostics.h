#pragma once
#include "AssetLinks.h"
#include "ComponentRegistry.h"
#include "Material_Basic.h"
#include "ScenePhysics.h"
#include "Scene.h"
#include "NameComponent.h"
#include "ModelComponent.h"
#include "RenderComponent.h"
#include "ControlHelp.h"
#include <unordered_set>
#include <map>
#include <filesystem>

namespace SceneDiagnostics {
struct Finding {
    GameObject::Id id=0;
    bool error=false;
    std::string object,code,detail;
};
struct Report {
    size_t objects=0;
    std::vector<Finding> findings;
    size_t Errors() const{
        return static_cast<size_t>(std::count_if(findings.begin(),findings.end(),[](const Finding& f){return f.error;}));
    }
};
inline bool open=false;

inline Report Scan(const Scene& scene){
    Report report;
    std::unordered_set<const GameObject*> members;
    std::unordered_set<GameObject::Id> ids;
    for(const auto* o:scene.GetObjects())if(o && !o->GetToBeRemoved())members.insert(o);
    report.objects=members.size();
    unsigned players=0,healths=0,zones=0,finish=0,activeCameras=0;
    struct Channel {unsigned pickups=0,doors=0,controls=0;};
    std::map<int,Channel> channels;
    std::vector<std::pair<GameObject*,int>> controls,finishes;
    auto issue=[&](const GameObject* o,bool error,const char* code,const std::string& message){
        const auto* name=o?o->GetComponent<NameComponent>():nullptr;
        report.findings.push_back({o?o->ObjectId():0,error,name?name->GetName():"Scene",code,message});
    };
    auto asset=[&](const GameObject* o,const std::string& path,bool error,const char* code){
        if(path.empty())return;
        std::error_code ec;
        const auto resolved=AssetLinks::Resolve(path);
        if(!std::filesystem::is_regular_file(resolved,ec))
            issue(o,error,code,"File missing: "+path);
    };
    auto fields=[&](const GameObject* o,const auto* part,const auto& schema,const char* category){
        if(!part)return;
        for(const auto& p:schema){
            if(p.visible && !p.visible(*part))continue;
            const float value=p.get(*part);
            if(!p.Valid(value) || (p.allowed && !p.allowed(*part,value)))
                issue(o,true,"Component",std::string(category)+": invalid "+p.range.name);
        }
    };
    for(auto* o:scene.GetObjects()){
        if(!o){issue(nullptr,true,"Reference","Null object slot");continue;}
        if(o->GetToBeRemoved())continue;
        if(!o->ObjectId() || !ids.insert(o->ObjectId()).second)
            issue(o,true,"Reference","Missing or duplicate object ID");
        if(o->GetParentScene()!=&scene)issue(o,true,"Reference","Object belongs to another scene");
        bool hierarchyOK=true;
        std::unordered_set<const GameObject*> ancestry;
        for(auto* p=o;p;p=p->Parent()){
            if(!members.count(p) || !ancestry.insert(p).second || ancestry.size()>128 || !p->HasComponent<TransformComponent>()){
                issue(o,true,"Reference","Parent chain is missing a node or transform, cyclic or too deep");hierarchyOK=false;break;
            }
        }
        for(const auto* part:o->GetComponents<Component>())
            if(part->GetParentObject()!=o)issue(o,true,"Reference","Component owner differs from object");
        if(!o->HasComponent<NameComponent>())issue(o,true,"Component","Missing Name component");
        auto* t=o->GetComponent<TransformComponent>();
        if(!t)issue(o,true,"Component","Missing Transform component");
        else if(hierarchyOK){
            const auto matrix=t->WorldNow();
            if(DirectX::XMMatrixIsNaN(matrix) || DirectX::XMMatrixIsInfinite(matrix))
                issue(o,true,"Component","Transform contains invalid numeric values");
        }
        if(auto* camera=o->GetComponent<CameraComponent>()){
            fields(o,camera,Components::lens,"Camera");
            if(camera->activeInGame)++activeCameras;
        }
        if(auto* light=o->GetComponent<LightComponent>()){
            fields(o,light,Components::illumination,"Light");
            const auto& d=light->data;
            if(d.type<LightProperties::Point || d.type>LightProperties::Directional ||
                !std::isfinite(d.color.x) || !std::isfinite(d.color.y) || !std::isfinite(d.color.z))
                issue(o,true,"Component","Invalid light type or tint");
        }
        if(auto* model=o->GetComponent<ModelComponent>()){
            if(!model->GetMesh() || !model->GetMaterial() || !o->HasComponent<RenderComponent>())
                issue(o,true,"Component","Mesh, material or renderer is missing");
            // Mesh data is embedded in snapshots, so absent original source is
            // a warning if the live mesh is still present.
            asset(o,model->GetFilePath(),!model->GetMesh(),"Mesh source");
            if(auto* material=model->GetMaterial()){
                asset(o,material->GetFilePath(),true,"Shader");
                if(auto* basic=dynamic_cast<Material_Basic*>(material)){
                    const auto& surface=basic->GetSurface();
                    asset(o,surface.baseColor,true,"Albedo");
                    asset(o,surface.metallicRoughness,true,"Metal/roughness");
                    asset(o,surface.normal,true,"Normal map");
                }
            }
        }
        asset(o,o->prefab.source,false,"Prefab source");
        if(!o->prefab.source.empty() && o->prefab.key.empty())
            issue(o,true,"Reference","Prefab source has no stable node key");
        auto* body=Components::physicsBody.Find(*o);
        auto* controller=Components::controller.Find(*o);
        auto* spin=Components::spin.Find(*o);
        auto* interaction=Components::interaction.Find(*o);
        auto* health=Components::health.Find(*o);
        auto* zone=Components::zone.Find(*o);
        fields(o,body,Components::physicsBody.fields,"Physics body");
        fields(o,controller,Components::controller.fields,"Player");
        fields(o,spin,Components::spin.fields,"Spin");
        fields(o,interaction,Components::interaction.fields,"Interaction");
        fields(o,health,Components::health.fields,"Health");
        fields(o,zone,Components::zone.fields,"Effect zone");
        const bool solid=body && body->settings.enabled,player=controller && controller->enabled;
        if(player){
            ++players;
            if(solid)issue(o,true,"Component","Player controller already supplies a capsule");
            if(t){
                const auto scale=t->GetScale();
                const auto rotation=t->GetLocalRotationRadians();
                if(std::abs(scale.x-1)>.0001f || std::abs(scale.y-1)>.0001f || std::abs(scale.z-1)>.0001f ||
                   std::abs(rotation.x)>.0001f || std::abs(rotation.z)>.0001f)
                    issue(o,true,"Component","Player requires unit scale and yaw-only rotation");
            }
        }
        if(health && health->enabled){
            ++healths;
            if(!player)issue(o,true,"Reference","Player health has no enabled Player controller");
        }
        if(zone && zone->settings.enabled){
            ++zones;
            if(!solid || !body->settings.trigger || body->settings.movable || !(body->settings.mask&1))
                issue(o,true,"Component","Effect zone requires static trigger detecting player bit 1");
        }
        if(solid || player){
            auto spec=player?Physics::CharacterMotor::Capsule():body->settings;
            if(spec.movable && o->Parent())issue(o,true,"Component","Dynamic body must be at scene root");
            if(spec.movable && spin && spin->enabled)issue(o,true,"Component","Dynamic body and Spin both drive rotation");
            Physics::Pose pose;
            const auto size=[](float v){return v>=.001f && v<=100000.f;};
            bool valid=t && hierarchyOK && ScenePhysics::Describe(*o,spec,pose);
            if(valid){
                switch(spec.shape){
                    case Physics::Shape::Box:valid=size(spec.halfX)&&size(spec.halfY)&&size(spec.halfZ);break;
                    case Physics::Shape::Sphere:valid=size(spec.radius);break;
                    case Physics::Shape::Capsule:valid=size(spec.radius)&&size(spec.height);break;
                    default:valid=false;
                }
            }
            if(!valid)issue(o,true,"Component","Invalid scaled collider or unsheared positive transform");
        }
        if(interaction && interaction->settings.enabled){
            const auto& s=interaction->settings;
            using A=Gameplay::Action;
            if(!solid || player || body->settings.trigger!=Gameplay::UsesTrigger(s.action))
                issue(o,true,"Reference","Interaction needs a compatible enabled Physics body");
            if(solid && s.action==A::Door && (body->settings.movable || o->Parent()))
                issue(o,true,"Component","Door requires static root body");
            if(solid && s.action==A::Finish && (body->settings.movable || !(body->settings.mask&1)))
                issue(o,true,"Component","Finish requires static trigger detecting player bit 1");
            auto& channel=channels[s.channel];
            if(s.action==A::Pickup)++channel.pickups;
            if(s.action==A::Door)++channel.doors;
            if(s.action==A::Button || s.action==A::Switch || s.action==A::Plate){
                ++channel.controls;controls.push_back({o,s.channel});
            }
            if(s.action==A::Finish){++finish;finishes.push_back({o,s.channel});}
        }
    }
    for(const auto& item:controls)
        if(item.second<=0 || !channels[item.second].doors)
            issue(item.first,false,"Reference","Control channel has no matching door");
    for(const auto& item:finishes){
        const auto c=channels[item.second];
        if(item.second<=0 || !c.pickups || (c.doors && !c.controls) || !players)
            issue(item.first,true,"Reference","Finish needs a positive channel, pickup, player and control for any linked door");
    }
    if(players>1)issue(nullptr,true,"Component","More than one enabled Player controller");
    if(finish>1)issue(nullptr,true,"Component","More than one enabled Finish zone");
    if(zones && !healths)issue(nullptr,true,"Reference","Effect zones require Player health");
    if(activeCameras>1)issue(nullptr,false,"Reference","More than one active game camera; first is used");
    return report;
}

// Disposable fixture; never change the active scene or touch an asset file.
inline Report Test(){
    Scene sample;
    sample.AddEmptyGameObject();
    auto healthy=Scan(sample);
    auto* bad=new GameObject("Broken fixture");
    sample.AddGameObject(bad);
    bad->prefab.source="../Game/Assets/Prefabs/__s14_missing_probe.prefab";
    auto* light=new LightComponent();
    light->data.type=99;
    bad->AddComponent(light);
    auto* interaction=new InteractionComponent();
    interaction->settings.action=Gameplay::Action::Button;
    interaction->settings.channel=123;
    bad->AddComponent(interaction);
    const auto position=bad->GetComponent<TransformComponent>()->GetPosition();
    const auto result=Scan(sample);
    const auto after=bad->GetComponent<TransformComponent>()->GetPosition();
    bool missing=false,invalid=false,broken=false;
    for(const auto& f:result.findings){
        missing|=f.code=="Prefab source";
        invalid|=f.detail=="Invalid light type or tint";
        broken|=f.detail=="Control channel has no matching door";
    }
    const bool ok=healthy.findings.empty() && missing && invalid && broken && sample.GetObjects().size()==2 &&
        light->data.type==99 && interaction->settings.channel==123 && position.x==after.x && position.y==after.y && position.z==after.z;
    std::ofstream(ok?"smoke-s14-health.txt":"smoke-errors.txt")
        <<"missing_asset="<<missing<<" invalid_component="<<invalid<<" broken_reference="<<broken<<" unchanged="<<ok<<std::endl;
    return result;
}

inline void Draw(Scene* scene,InspectorUI* inspector){
    const bool probe=ControlHelp::Smoke() && ImGui::GetFrameCount()==130;
    if(!open && !probe)return;
    static Report result;
    static std::weak_ptr<int> contents;
    static bool scanned=false;
    static bool errorsOnly=false;
    Report fixture;
    if(probe){
        fixture=Test();
        ImGui::SetNextWindowPos({235,145},ImGuiCond_Always);
        ImGui::SetNextWindowSize({410,275},ImGuiCond_Always);
    }else{
        ImGui::SetNextWindowSize({480,340},ImGuiCond_FirstUseEver);
    }
    if(ImGui::Begin("Scene health",probe?nullptr:&open,probe?ImGuiWindowFlags_NoInputs|ImGuiWindowFlags_NoSavedSettings:0)){
        const auto current=scene?scene->Contents().lock():std::shared_ptr<int>{};
        const bool stale=!scanned || contents.lock()!=current;
        if(!probe){
            ImGui::BeginDisabled(!scene);
            const bool scan=ImGui::Button("Scan scene");
            ImGui::EndDisabled();
            if(scene && (stale || scan)){
                result=Scan(*scene);contents=current;scanned=true;
            }
            ImGui::SameLine();ImGui::Checkbox("Errors only",&errorsOnly);
        }
        const auto& report=probe?fixture:result;
        ImGui::TextDisabled(probe?"Read-only disposable test fixture":"Read-only snapshot. Rescan after scene edits.");
        ImGui::Text("%zu objects  /  %zu errors  /  %zu warnings",report.objects,report.Errors(),report.findings.size()-report.Errors());
        ImGui::Separator();
        if(report.findings.empty())ImGui::TextColored({.36f,.88f,.76f,1.f},"No findings in supported checks");
        for(size_t i=0;i<report.findings.size();++i){
            const auto& finding=report.findings[i];
            if(!probe && errorsOnly && !finding.error)continue;
            ImGui::PushID(static_cast<int>(i));
            ImGui::TextColored(finding.error?ImVec4{1,.42f,.35f,1}:ImVec4{1,.75f,.36f,1},
                "%s  /  %s",finding.error?"ERROR":"WARNING",finding.code.c_str());
            if(ImGui::Selectable(finding.object.c_str()) && !probe && scene && inspector && finding.id){
                for(auto* o:scene->GetObjects())
                    if(o->ObjectId()==finding.id && !o->GetToBeRemoved()){inspector->SetHighlightedGameObject(o);break;}
            }
            ImGui::TextWrapped("%s",finding.detail.c_str());
            ImGui::Separator();
            ImGui::PopID();
        }
    }
    ImGui::End();
}
}
