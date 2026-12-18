#include "VanaheimPCH.h"
#include "ScenePhysics.h"
#include "Scene.h"
#include "GameObject.h"
#include "PhysicsBodyComponent.h"
#include "SpinComponent.h"
#include "PlayerControllerComponent.h"
#include "InteractionComponent.h"
#include "HealthComponents.h"
#include "NameComponent.h"
#include <algorithm>
#include <stdexcept>

namespace {
bool ReadPose(GameObject& obj,Physics::Pose& pose,DirectX::XMFLOAT3& size){
    using namespace DirectX;
    const auto matrix=obj.GetComponent<TransformComponent>()->WorldNow();
    XMVECTOR scale,rotation,translation;
    if(XMMatrixIsNaN(matrix) || XMMatrixIsInfinite(matrix) ||
       !XMMatrixDecompose(&scale,&rotation,&translation,matrix))return false;
    XMStoreFloat3(&size,scale);
    if(size.x<=0 || size.y<=0 || size.z<=0)return false;
    const auto check=XMMatrixScalingFromVector(scale)*XMMatrixRotationQuaternion(rotation);
    for(int i=0;i<3;++i)
        if(!XMVector3NearEqual(check.r[i],matrix.r[i],XMVectorReplicate(.001f)))return false;
    XMFLOAT4 q;
    XMStoreFloat4(&q,rotation);
    pose={{XMVectorGetX(translation),XMVectorGetY(translation),XMVectorGetZ(translation)},q.x,q.y,q.z,q.w};
    return true;
}
void WritePose(TransformComponent& transform,const Physics::Pose& p){
    using namespace DirectX;
    XMFLOAT4X4 r;
    XMStoreFloat4x4(&r,XMMatrixRotationQuaternion(XMVectorSet(p.qx,p.qy,p.qz,p.qw)));
    // Same pitch/yaw/roll order as TransformComponent::WorldNow, preserving authored scale.
    const float h=std::hypot(r._31,r._33);
    transform.SetLocalRotation({std::atan2(-r._32,h),h>.00001f?std::atan2(r._31,r._33):std::atan2(-r._13,r._11),
        h>.00001f?std::atan2(r._12,r._22):0.f,1.f});
    transform.SetLocalPosition({p.position.x,p.position.y,p.position.z});
}
}

bool ScenePhysics::Describe(GameObject& obj,Physics::Settings& settings,Physics::Pose& pose){
    DirectX::XMFLOAT3 scale;
    if(!ReadPose(obj,pose,scale))return false;
    settings.offsetX*=scale.x;
    settings.offsetY*=scale.y;
    settings.offsetZ*=scale.z;
    settings.halfX*=scale.x;
    settings.halfY*=scale.y;
    settings.halfZ*=scale.z;
    settings.radius*=settings.shape==Physics::Shape::Sphere?
            (std::max)({scale.x,scale.y,scale.z}):(std::max)(scale.x,scale.z);
    settings.height*=scale.y;
    return true;
}

ScenePhysics::ScenePhysics(Scene& scene){
    for(auto* obj:scene.GetObjects()){
        auto* component=obj->GetComponent<PhysicsBodyComponent>();
        auto* controller=obj->GetComponent<PlayerControllerComponent>();
        const bool controlled=controller && controller->enabled;
        const bool body=component && component->settings.enabled;
        if(obj->GetToBeRemoved())continue;
        if(auto* part=obj->GetComponent<PlayerHealthComponent>();part && part->enabled){
            if(!controlled)throw std::runtime_error(obj->GetComponent<NameComponent>()->GetName()+
                " needs an enabled Player controller for Player health.");
            health.Enable(part->maximum);
        }
        if(auto* zone=obj->GetComponent<EffectZoneComponent>();zone && zone->settings.enabled){
            if(!body || !component->settings.trigger || component->settings.movable || !(component->settings.mask&1))
                throw std::runtime_error(obj->GetComponent<NameComponent>()->GetName()+
                    " needs a static Physics body with Trigger enabled and player mask bit 1.");
            health.Add(obj->ObjectId(),zone->settings);
        }
        if(auto* action=obj->GetComponent<InteractionComponent>();action && action->settings.enabled){
            const auto& spec=action->settings;
            const auto& label=obj->GetComponent<NameComponent>()->GetName();
            if(!body || controlled)throw std::runtime_error(label+" needs an enabled Physics body for interaction.");
            if(component->settings.trigger!=Gameplay::UsesTrigger(spec.action))
                throw std::runtime_error(label+" needs Trigger on for pressure plates and finish zones only.");
            if(spec.action==Gameplay::Action::Finish && (component->settings.movable || !(component->settings.mask&1)))
                throw std::runtime_error(label+" needs a static trigger that detects player mask bit 1.");
            if(spec.action==Gameplay::Action::Door && (component->settings.movable || obj->Parent()))
                throw std::runtime_error(label+" needs a static root body for a lifting door.");
            interactions.Register(obj->ObjectId(),spec,label);
        }
        if(!controlled && !body)continue;
        auto settings=controlled?Physics::CharacterMotor::Capsule():component->settings;
        const auto name=obj->GetComponent<NameComponent>()->GetName();
        if(settings.movable && obj->Parent())
            throw std::runtime_error(name+" needs to be at the scene root for dynamic physics.");
        auto* spin=obj->GetComponent<SpinComponent>();
        if(settings.movable && spin && spin->enabled)
            throw std::runtime_error(name+" has two rotation drivers. Disable Spin or Dynamic.");
        Physics::Pose pose;
        if(!Describe(*obj,settings,pose))
            throw std::runtime_error(name+" needs a positive, unsheared physics transform.");
        if(controlled){
            if(player)throw std::runtime_error("Only one Player controller can be enabled in Play.");
            if(body)throw std::runtime_error(name+" already has a player capsule. Disable Physics body.");
            auto* transform=obj->GetComponent<TransformComponent>();
            const auto rotation=transform->GetLocalRotationRadians();
            const auto size=transform->GetScale();
            if(std::abs(rotation.x)>.0001f || std::abs(rotation.z)>.0001f ||
               std::abs(size.x-1)>.0001f || std::abs(size.y-1)>.0001f || std::abs(size.z-1)>.0001f)
                throw std::runtime_error(name+" needs unit scale and yaw-only rotation for player movement.");
            player.emplace(obj->ObjectId(),pose,rotation.y,controller->movement);
        }
        if(!simulation.Add(obj->ObjectId(),settings,pose))
            throw std::runtime_error(name+" has invalid physics dimensions or properties.");
        links.push_back({obj,obj->Lifetime(),obj->ObjectId(),settings.movable});
    }
    interactions.PrepareObjective();
    if(interactions.HasObjective() && !player)
        throw std::runtime_error("Add a Player controller to use a Finish zone.");
    if(health.HasZones() && !health.Enabled())
        throw std::runtime_error("Effect zones require Player health on the Player controller.");
}
void ScenePhysics::Interact(Scene& scene,GameObject& camera,bool use){
    if(interactions.Empty())return;
    using namespace DirectX;
    auto* view=camera.GetComponent<TransformComponent>();
    const auto& p=view->GetPosition();
    const auto basis=XMMatrixRotationRollPitchYawFromVector(XMLoadFloat4(&view->GetLocalRotationRadians()));
    XMFLOAT3 dir;
    XMStoreFloat3(&dir,basis.r[2]);
    interactions.Tick(simulation,player && !health.Respawned()?player->Body():0,{p.x,p.y,p.z},{dir.x,dir.y,dir.z},use);
    if(interactions.changed.empty())return;
    for(auto* obj:scene.GetObjects()){
        const auto id=obj->ObjectId();
        if(std::find(interactions.changed.begin(),interactions.changed.end(),id)==interactions.changed.end())continue;
        if(simulation.GetSettings(id)){
            const auto pos=simulation.GetPose(id).position;
            obj->GetComponent<TransformComponent>()->SetLocalPosition({pos.x,pos.y,pos.z});
        }else{
            obj->SetRemoveFlag();
            scene.SetCleanSeneFlag();
        }
    }
    SyncEdits();
}

bool ScenePhysics::MissingStaticSupport() const {
    bool falling=false;
    for(const auto& link:links){
        const auto* s=simulation.GetSettings(link.id);
        if(!s)continue;
        if(!s->movable && !s->trigger && s->mask)return false;
        if(s->movable && s->gravity)falling=true;
    }
    return falling;
}

void ScenePhysics::SyncEdits(GameObject* moved){
    for(auto it=links.begin();it!=links.end();){
        auto* obj=it->object;
        const bool controlled=player && player->Body()==it->id;
        if(it->lifetime.expired() || obj->GetToBeRemoved() ||
           (controlled?!obj->HasComponent<PlayerControllerComponent>():!obj->HasComponent<PhysicsBodyComponent>())){
            if(controlled)player.reset();
            simulation.Remove(it->id);
            it=links.erase(it);
            continue;
        }
        if(controlled && obj==moved)player->ClearSupport();
        // Dynamic bodies own their poses until the runtime inspector teleports one.
        if(!it->movable || obj==moved){
            Physics::Pose pose;
            DirectX::XMFLOAT3 scale;
            if(ReadPose(*obj,pose,scale)){
                const auto old=simulation.GetPose(it->id);
                const auto& a=old.position;
                const auto& b=pose.position;
                const float dot=old.qx*pose.qx+old.qy*pose.qy+old.qz*pose.qz+old.qw*pose.qw;
                if(obj==moved || a.x!=b.x || a.y!=b.y || a.z!=b.z || std::abs(dot)<.9999999f)
                    simulation.Teleport(it->id,pose);
            }
        }
        ++it;
    }
}
void ScenePhysics::Step(const Physics::Command& command){
    if(links.empty())return;
    SyncEdits();
    const bool recovered=player && player->Drive(simulation,command);
    simulation.Step();
    if(player){
        player->AfterStep(simulation);
        health.Tick(simulation,*player,recovered,command.reset);
    }
    for(const auto& link:links)if(link.movable){
        auto* transform=link.object->GetComponent<TransformComponent>();
        WritePose(*transform,simulation.GetPose(link.id));
        if(player && link.id==player->Body())transform->SetLocalRotation({0,player->Yaw(),0,1});
    }
}
