#pragma once
#include "PlaySession.h"
#include "EditorHistory.h"
#include "RenderComponent.h"
#include <cmath>
#include <optional>
#include <unordered_map>

// One instance per editor Play session. Keep the last authored input for each
// field, never an object snapshot that could include later simulation results.
class LiveProperties final {
    using Id=GameObject::Id;
    struct Patch {
        std::optional<float> x,y,z,speed;
        std::optional<bool> spin,visible;
    };
    std::unordered_map<Id,Patch> pending;
    std::weak_ptr<int> document,world;
    EditorHistory& history;
    Id revision,applied=0;
    bool Editable(GameObject& obj) const {
        return !world.expired() && obj.GetParentScene() &&
            obj.GetParentScene()->Contents().lock()==world.lock() &&
            !obj.GetToBeRemoved() && !obj.locked;
    }
    Patch& Edit(GameObject& obj){
        if(applied==obj.ObjectId())applied=0;
        return pending[obj.ObjectId()];
    }
public:
    LiveProperties(Scene& source,PlaySession& play,EditorHistory& edits)
        :document(source.Contents()),world(play.World().Contents()),history(edits),revision(edits.RevisionId()){}
    bool Pending(Id id) const {return pending.count(id)!=0;}
    bool Applied(Id id) const {return id==applied;}
    bool Position(PlaySession& play,GameObject& obj,DirectX::XMFLOAT3 value){
        auto valid=[](float v){return std::isfinite(v) && std::abs(v)<=100000.f;};
        if(!Editable(obj) || obj.GetParentScene()!=&play.World() ||
           !valid(value.x) || !valid(value.y) || !valid(value.z))return false;
        auto* t=obj.GetComponent<TransformComponent>();
        const auto old=t->GetPosition();
        if(old.x==value.x && old.y==value.y && old.z==value.z)return false;
        auto& patch=Edit(obj);
        if(old.x!=value.x)patch.x=value.x;
        if(old.y!=value.y)patch.y=value.y;
        if(old.z!=value.z)patch.z=value.z;
        t->Translate(value);
        play.Bodies().SyncEdits(&obj);
        play.navigation.Rebuild(play.World(),play.Bodies());
        play.FollowPlayer();
        play.World().FixedUpdate(0.f);
        return true;
    }
    bool Spin(PlaySession& play,GameObject& obj,bool enabled,float speed){
        if(!Editable(obj) || obj.GetParentScene()!=&play.World() ||
           !std::isfinite(speed) || std::abs(speed)>720.f)return false;
        auto* spin=obj.GetComponent<SpinComponent>();
        auto* body=play.Bodies().Simulation().GetSettings(obj.ObjectId());
        if(!spin || (body && body->movable) ||
           (spin->enabled==enabled && spin->degreesPerSecond==speed))return false;
        auto& patch=Edit(obj);
        if(spin->enabled!=enabled)patch.spin=enabled;
        if(spin->degreesPerSecond!=speed)patch.speed=speed;
        spin->enabled=enabled;
        spin->degreesPerSecond=speed;
        return true;
    }
    bool Visible(GameObject& obj,bool value){
        auto* render=obj.GetComponent<RenderComponent>();
        if(!Editable(obj) || !obj.HasComponent<ModelComponent>() || !render ||
           render->GetCanRenderComponent()==value)return false;
        Edit(obj).visible=value;
        render->SetCanRenderComponent(value);
        return true;
    }

    // Reject a changed document, replaced selection or missing component
    // before writing any field. Explicit Apply creates one undoable edit.
    bool Apply(Scene& source,PlaySession& play){
        const auto id=play.selected;
        const auto it=pending.find(id);
        if(it==pending.end() || document.expired() || source.Contents().lock()!=document.lock() ||
           world.expired() || play.World().Contents().lock()!=world.lock() ||
           history.RevisionId()!=revision || play.Complete())return false;
        auto find=[id](Scene& scene)->GameObject*{
            for(auto* obj:scene.GetObjects())if(obj->ObjectId()==id)return obj;
            return nullptr;
        };
        auto* live=find(play.World());
        auto* target=find(source);
        if(!live || !Editable(*live) || !target || target->locked || target->GetToBeRemoved())return false;
        const auto& patch=it->second;
        auto* t=target->GetComponent<TransformComponent>();
        auto* spin=target->GetComponent<SpinComponent>();
        auto* render=target->GetComponent<RenderComponent>();
        if(!t || ((patch.spin || patch.speed) && (!spin || !live->HasComponent<SpinComponent>())) ||
           (patch.visible && (!render || !target->HasComponent<ModelComponent>() || !live->HasComponent<ModelComponent>())))
            return false;
        history.Group("Apply Play edits",[&]{
            if(patch.x || patch.y || patch.z){
                auto p=t->GetPosition();
                if(patch.x)p.x=*patch.x;
                if(patch.y)p.y=*patch.y;
                if(patch.z)p.z=*patch.z;
                t->Translate(p);
            }
            if(patch.spin)spin->enabled=*patch.spin;
            if(patch.speed)spin->degreesPerSecond=*patch.speed;
            if(patch.visible)render->SetCanRenderComponent(*patch.visible);
        });
        // The source scene is paused until Stop, which can run after the
        // engine's fixed step. Refresh only transform caches, never scripts.
        if(patch.x || patch.y || patch.z){
            for(auto* obj:source.GetObjects()){
                for(auto* node=obj;node;node=node->Parent()){
                    if(node!=target)continue;
                    Component* transform=obj->GetComponent<TransformComponent>();
                    transform->FixedUpdate(0.f);
                    break;
                }
            }
        }
        revision=history.RevisionId();
        pending.erase(it);
        applied=id;
        return true;
    }
};
