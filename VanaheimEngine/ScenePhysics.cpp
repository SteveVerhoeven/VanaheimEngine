#include "VanaheimPCH.h"
#include "ScenePhysics.h"
#include "Scene.h"
#include "GameObject.h"
#include "PhysicsBodyComponent.h"
#include "SpinComponent.h"
#include "PlayerControllerComponent.h"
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
        if((!controlled && !body) || obj->GetToBeRemoved())continue;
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
    if(player)player->Drive(simulation,command);
    simulation.Step();
    if(player)player->AfterStep(simulation);
    for(const auto& link:links)if(link.movable){
        auto* transform=link.object->GetComponent<TransformComponent>();
        WritePose(*transform,simulation.GetPose(link.id));
        if(player && link.id==player->Body())transform->SetLocalRotation({0,player->Yaw(),0,1});
    }
}
