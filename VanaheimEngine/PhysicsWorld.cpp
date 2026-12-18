#include "PhysicsWorld.h"
#include <cmath>
#include <chrono>
#include <map>
#ifdef _MSC_VER
#pragma warning(push,0)
#endif
#include <reactphysics3d/reactphysics3d.h>
#ifdef _MSC_VER
#pragma warning(pop)
#endif

namespace Physics {
namespace rp=reactphysics3d;
namespace {
rp::Vector3 Native(Vec3 v){return {v.x,v.y,v.z};}
Vec3 Read(const rp::Vector3& v){return {v.x,v.y,v.z};}
bool Valid(Vec3 v){
    return std::abs(v.x)<=1.e7f && std::abs(v.y)<=1.e7f && std::abs(v.z)<=1.e7f;
}
bool Valid(const Pose& p){
    const float norm=p.qx*p.qx+p.qy*p.qy+p.qz*p.qz+p.qw*p.qw;
    return Valid(p.position) && std::abs(norm-1.f)<.001f;
}
rp::Transform Native(const Pose& p){
    return {Native(p.position),rp::Quaternion(p.qx,p.qy,p.qz,p.qw).getUnit()};
}
bool Valid(const Settings& s){
    const auto size=[](float v){return v>=.001f && v<=100000.f;};
    if(!Valid(Vec3{s.offsetX,s.offsetY,s.offsetZ}))return false;
    if(!s.enabled || !s.category || !size(s.mass) || !(s.friction>=0 && s.friction<=10) ||
       !(s.bounce>=0 && s.bounce<=1))return false;
    switch(s.shape){
    case Shape::Box: return size(s.halfX) && size(s.halfY) && size(s.halfZ);
    case Shape::Sphere: return size(s.radius);
    case Shape::Capsule: return size(s.radius) && size(s.height);
    }
    return false;
}
struct Entry {
    Id id;
    Settings settings;
    rp::RigidBody* body;
    rp::CollisionShape* shape;
};
Id Identify(const rp::Body* body){return static_cast<const Entry*>(body->getUserData())->id;}
struct Closest final : rp::RaycastCallback {
    Id ignore=0;
    bool triggers=false;
    std::optional<Hit> result;
    rp::decimal notifyRaycastHit(const rp::RaycastInfo& info) override {
        const Id id=Identify(info.body);
        if(id==ignore || (!triggers && info.collider->getIsTrigger()))return -1.f;
        if(!result || info.hitFraction<result->fraction)
            result=Hit{id,Read(info.worldPoint),Read(info.worldNormal),info.hitFraction};
        return result->fraction;
    }
};
}

bool FitBox(Settings& settings,Vec3 center,Vec3 extents,bool solidFloor){
    if(!Valid(center) || !Valid(extents) || extents.x<0 || extents.y<0 || extents.z<0)return false;
    if(solidFloor && (extents.x<.001f || extents.z<.001f))return false;
    if(extents.x+extents.y+extents.z<.001f)return false;
    Settings box=solidFloor?Settings{}:settings;
    box.shape=Shape::Box;
    box.halfX=extents.x<.001f?.001f:extents.x;
    box.halfY=solidFloor && extents.y<.125f?.125f:(extents.y<.001f?.001f:extents.y);
    box.halfZ=extents.z<.001f?.001f:extents.z;
    box.offsetX=center.x;
    box.offsetY=solidFloor?center.y+extents.y-box.halfY:center.y;
    box.offsetZ=center.z;
    if(std::abs(box.offsetX)>100000 || std::abs(box.offsetY)>100000 || std::abs(box.offsetZ)>100000 ||
       box.halfX>100000 || box.halfY>100000 || box.halfZ>100000)return false;
    settings=box;
    return true;
}

struct World::Impl final : rp::EventListener {
    rp::PhysicsCommon common;
    rp::PhysicsWorld* world=common.createPhysicsWorld();
    std::map<Id,Entry> entries; // Stable addresses even when new objects are added.
    std::vector<Event> events;
    Impl(){world->setEventListener(this);}
    ~Impl() override {
        world->setEventListener(nullptr);
        common.destroyPhysicsWorld(world); // PhysicsCommon releases shapes last.
    }
    void onContact(const rp::CollisionCallback::CallbackData& data) override {
        using Type=rp::CollisionCallback::ContactPair::EventType;
        for(rp::uint32 i=0;i<data.getNbContactPairs();++i){
            const auto pair=data.getContactPair(i);
            const auto type=pair.getEventType();
            events.push_back({Identify(pair.getBody1()),Identify(pair.getBody2()),false,
                type==Type::ContactStart?Phase::Begin:type==Type::ContactExit?Phase::End:Phase::Stay,
                type!=Type::ContactExit && pair.getNbContactPoints()?pair.getContactPoint(0).getWorldNormal().y:0.f});
        }
    }
    void onTrigger(const rp::OverlapCallback::CallbackData& data) override {
        using Type=rp::OverlapCallback::OverlapPair::EventType;
        for(rp::uint32 i=0;i<data.getNbOverlappingPairs();++i){
            const auto pair=data.getOverlappingPair(i);
            const auto type=pair.getEventType();
            events.push_back({Identify(pair.getBody1()),Identify(pair.getBody2()),true,
                type==Type::OverlapStart?Phase::Begin:type==Type::OverlapExit?Phase::End:Phase::Stay});
        }
    }
};

World::World():impl(std::make_unique<Impl>()){}
World::~World()=default;
bool World::Add(Id id,const Settings& s,const Pose& pose){
    if(!id || !Valid(s) || !Valid(pose) || impl->entries.count(id))return false;
    auto& common=impl->common;
    rp::CollisionShape* shape=nullptr;
    switch(s.shape){
    case Shape::Box: shape=common.createBoxShape({s.halfX,s.halfY,s.halfZ});break;
    case Shape::Sphere: shape=common.createSphereShape(s.radius);break;
    case Shape::Capsule: shape=common.createCapsuleShape(s.radius,s.height);break;
    }
    auto* body=impl->world->createRigidBody(Native(pose));
    auto it=impl->entries.emplace(id,Entry{id,s,body,shape}).first;
    body->setUserData(&it->second);
    body->setType(s.movable?rp::BodyType::DYNAMIC:rp::BodyType::STATIC);
    const rp::Vector3 offset{s.offsetX,s.offsetY,s.offsetZ};
    auto* collider=body->addCollider(shape,rp::Transform(offset,rp::Quaternion::identity()));
    collider->setIsTrigger(s.trigger);
    collider->setCollisionCategoryBits(s.category);
    collider->setCollideWithMaskBits(s.mask);
    collider->getMaterial().setFrictionCoefficient(s.friction);
    collider->getMaterial().setBounciness(s.bounce);
    if(s.movable){
        if(s.upright){
            body->setAngularLockAxisFactor({0,0,0});
            body->setIsAllowedToSleep(false);
        }
        body->setLocalCenterOfMass(offset);
        body->setMass(s.mass);
        body->setLocalInertiaTensor(shape->getLocalInertiaTensor(s.mass));
        body->enableGravity(s.gravity);
    }
    return true;
}
void World::Remove(Id id){
    auto it=impl->entries.find(id);
    if(it==impl->entries.end())return;
    const auto& entry=it->second;
    impl->world->destroyRigidBody(entry.body);
    auto& common=impl->common;
    switch(entry.settings.shape){
    case Shape::Box: common.destroyBoxShape(static_cast<rp::BoxShape*>(entry.shape));break;
    case Shape::Sphere: common.destroySphereShape(static_cast<rp::SphereShape*>(entry.shape));break;
    case Shape::Capsule: common.destroyCapsuleShape(static_cast<rp::CapsuleShape*>(entry.shape));break;
    }
    impl->entries.erase(it);
}
const Settings* World::GetSettings(Id id) const {
    auto it=impl->entries.find(id);
    return it==impl->entries.end()?nullptr:&it->second.settings;
}
Pose World::GetPose(Id id) const {
    const auto& t=impl->entries.at(id).body->getTransform();
    const auto& q=t.getOrientation();
    return {Read(t.getPosition()),q.x,q.y,q.z,q.w};
}
Vec3 World::Velocity(Id id) const {return Read(impl->entries.at(id).body->getLinearVelocity());}
bool World::SetVelocity(Id id,Vec3 velocity){
    const auto* s=GetSettings(id);
    if(!s || !s->movable || !Valid(velocity))return false;
    impl->entries.at(id).body->setLinearVelocity(Native(velocity));
    return true;
}
bool World::Teleport(Id id,const Pose& pose){
    const auto* s=GetSettings(id);
    if(!s || !Valid(pose))return false;
    auto* body=impl->entries.at(id).body;
    body->setTransform(Native(pose));
    if(s->movable){
        body->setIsSleeping(false);
        body->setLinearVelocity({0,0,0});
        body->setAngularVelocity({0,0,0});
    }
    return true;
}
bool World::CanLift(Id id,float deltaY) const {
    const auto* s=GetSettings(id);
    if(!s || s->movable || s->trigger || !std::isfinite(deltaY))return false;
    auto destination=GetPose(id);
    destination.position.y+=deltaY;
    if(!Valid(destination))return false;
    const auto bounds=impl->entries.at(id).body->getAABB();
    auto low=bounds.getMin(),high=bounds.getMax();
    if(deltaY<0)low.y+=deltaY;else high.y+=deltaY;
    const rp::AABB path(low,high);
    for(const auto& item:impl->entries){
        const auto& b=item.second;
        if(!b.settings.movable || b.settings.trigger || !(b.settings.mask&s->category) ||
           !(b.settings.category&s->mask))continue;
        if(path.testCollision(b.body->getAABB()))return false;
    }
    return true;
}
void World::Step(){
    impl->events.clear();
    impl->world->update(static_cast<float>(Interval));
}
const std::vector<Event>& World::Events() const {return impl->events;}
std::optional<Hit> World::Raycast(Vec3 start,Vec3 end,std::uint16_t mask,Id ignore,bool includeTriggers) const {
    if(!mask || !Valid(start) || !Valid(end) || (Native(end)-Native(start)).lengthSquare()<1.e-10f)return {};
    Closest hit;
    hit.ignore=ignore;
    hit.triggers=includeTriggers;
    impl->world->raycast(rp::Ray(Native(start),Native(end)),&hit,mask);
    return hit.result;
}
}
