#pragma once
#include "NavigationMesh.h"
#include <utility>
#include "GameObject.h"
#include "Scene.h"
#include "ScenePhysics.h"
#include "HealthComponents.h"
#include "InteractionComponent.h"

// Only the Play copy owns this cache. Geometry comes from the same world as
// the controller and interactions, including the gate's current lifted pose.
class StationNavigation final {
    using Point=Navigation::Point;
    using Rect=Navigation::Rect;
    using Path=Navigation::Path;
    struct Box {Rect footprint; float bottom,top;};
    Physics::Id floorId=0,target=0;
    float ground=0,eyeHeight=0,reach=0;
    bool trigger=false;
    Physics::Vec3 destination{};
    Navigation::Mesh walk,safe;
    Point lastQuery{};
    Path route;
    std::vector<Rect> hazards;
    Rect deck;
    bool avoiding=false;
    unsigned revision=0;

    // Project the scaled local box, including its rotated centre offset.
    static Box Bounds(const Physics::Settings& s,const Physics::Pose& pose){
        using namespace DirectX;
        const auto rotation=XMMatrixRotationQuaternion(XMVectorSet(pose.qx,pose.qy,pose.qz,pose.qw));
        const auto offset=XMVector3TransformNormal(XMVectorSet(s.offsetX,s.offsetY,s.offsetZ,0),rotation);
        const auto extent=XMVectorAdd(XMVectorScale(XMVectorAbs(rotation.r[0]),s.halfX),
            XMVectorAdd(XMVectorScale(XMVectorAbs(rotation.r[1]),s.halfY),
                        XMVectorScale(XMVectorAbs(rotation.r[2]),s.halfZ)));
        const auto center=XMVectorAdd(offset,XMVectorSet(pose.position.x,pose.position.y,pose.position.z,0));
        XMFLOAT3 lo,hi;
        XMStoreFloat3(&lo,XMVectorSubtract(center,extent));
        XMStoreFloat3(&hi,XMVectorAdd(center,extent));
        return {{lo.x,lo.z,hi.x,hi.z},lo.y,hi.y};
    }
    Path Approach(const Navigation::Mesh& mesh,Point start,const ScenePhysics& bodies,
                  const Physics::World& world) const {
        const Point goal{destination.x,destination.z};
        if(trigger)return mesh.Find(start,goal);
        if(!mesh.Walkable(start) || !(reach>0))return {};
        // A pickup or button is solid. Finish the route at a point where
        // aiming at its centre actually hits it before another collider.
        const auto visible=[&](Point p){
            const auto hit=world.Raycast({p.x,ground+eyeHeight,p.z},destination,
                                         65535,bodies.Player()->Body());
            const float distance=std::hypot(Navigation::Distance(p,goal),ground+eyeHeight-destination.y);
            return hit && hit->id==target && hit->fraction*distance<=reach;
        };
        const float radius=(std::min)(1.65f,reach*.8f);
        if(Navigation::Distance(start,goal)<=radius+.15f && visible(start))return {start,start};
        Path best;
        float length=(std::numeric_limits<float>::max)();
        for(int i=0;i<12;++i){
            const float angle=static_cast<float>(i)*DirectX::XM_2PI/12.f;
            const Point p{goal.x+radius*std::sin(angle),goal.z-radius*std::cos(angle)};
            if(!mesh.Walkable(p) || Navigation::Distance(start,p)>=length || !visible(p))continue;
            auto path=mesh.Find(start,p);
            if(path.empty())continue;
            const float distance=Navigation::Length(path);
            if(distance<length){length=distance;best=std::move(path);}
        }
        return best;
    }
    void Plan(ScenePhysics& bodies){
        const auto& world=bodies.Simulation();
        const auto pos=world.GetPose(bodies.Player()->Body()).position;
        lastQuery={pos.x,pos.z};
        route=Approach(safe,lastQuery,bodies,world);
        avoiding=!route.empty();
        // Keep a way out if the player is already standing on the cable.
        if(!avoiding)route=Approach(walk,lastQuery,bodies,world);
    }
public:
    bool showMap=true;
    bool showCells=false;
    bool Enabled() const {return floorId!=0;}
    bool AvoidingDamage() const {return avoiding;}
    const Navigation::Mesh& Surface() const {return walk;}
    const Navigation::Mesh& SafeSurface() const {return safe;}
    unsigned Revision() const {return revision;}
    const Path& Route() const {return route;}
    // A short final approach can switch to aiming. At an intermediate
    // corner keep guiding to the bend even at very short range.
    const Point* Waypoint() const {
        if(route.size()<2 || (route.size()==2 && Navigation::Distance(route[0],route[1])<=.35f))
            return nullptr;
        return &route[1];
    }
    const Rect& Deck() const {return deck;}
    const std::vector<Rect>& Hazards() const {return hazards;}
    Physics::Vec3 Destination() const {return destination;}
    Physics::Id Target() const {return target;}

    void Attach(Scene& scene,ScenePhysics& bodies){
        if(auto* floorObject=scene.GetObjectByName("Platform 07")){
            floorId=floorObject->ObjectId();
            Rebuild(scene,bodies);
        }
    }
    void Rebuild(Scene& scene,ScenePhysics& bodies){
        if(!Enabled())return;
        ++revision;
        route.clear();
        walk={};
        safe={};
        hazards.clear();
        target=0;
        avoiding=false;
        const auto& world=bodies.Simulation();
        const auto* base=world.GetSettings(floorId);
        if(!base || !bodies.Player() || base->shape!=Physics::Shape::Box ||
           base->trigger || base->movable)return;
        const auto pose=world.GetPose(floorId);
        if(std::abs(pose.qx)+std::abs(pose.qy)+std::abs(pose.qz)>.0001f)return;
        const auto support=Bounds(*base,pose);
        deck=support.footprint;
        ground=support.top;
        const auto agent=Physics::CharacterMotor::Capsule();
        const float height=agent.height+2*agent.radius;
        eyeHeight=height*.5f+.72f;
        const auto objective=bodies.Actions().Target();
        std::vector<Rect> walls;
        for(auto* obj:scene.GetObjects()){
            const auto id=obj->ObjectId();
            if(id==floorId || id==bodies.Player()->Body())continue;
            const auto* s=world.GetSettings(id);
            if(!s || !(s->mask&agent.category) || !(s->category&agent.mask))continue;
            // This prototype uses static boxes. Fail closed on unsupported
            // solid geometry instead of offering a path through it.
            if(s->shape!=Physics::Shape::Box || s->movable){
                if(!s->trigger)return;
                continue;
            }
            const auto box=Bounds(*s,world.GetPose(id));
            if(id==objective){
                const auto center=box.footprint.Center();
                destination={center.x,(box.bottom+box.top)*.5f,center.z};
                trigger=s->trigger;
                auto* action=obj->GetComponent<InteractionComponent>();
                reach=action?action->settings.reach:0.f;
                target=id;
            }
            if(box.top<=ground || box.bottom>=ground+height)continue;
            if(!s->trigger)walls.push_back(box.footprint);
            else if(auto* zone=obj->GetComponent<EffectZoneComponent>();
                    zone && zone->settings.enabled && zone->settings.effect==Gameplay::Effect::Damage)
                hazards.push_back(box.footprint);
        }
        // Small steering margin beyond the collision radius.
        const float clearance=agent.radius+.04f;
        if(!walk.Build(deck,walls,clearance))return;
        walls.insert(walls.end(),hazards.begin(),hazards.end());
        safe.Build(deck,walls,clearance);
        if(target)Plan(bodies);
    }
    void Update(Scene& scene,ScenePhysics& bodies){
        if(!Enabled())return;
        const auto& actions=bodies.Actions();
        if(actions.Complete() || !bodies.Player()){target=0;avoiding=false;route.clear();return;}
        if(!actions.changed.empty() || (walk.Count() && target!=actions.Target())){
            Rebuild(scene,bodies);
            return;
        }
        if(!target || !walk.Count())return;
        const auto pos=bodies.Simulation().GetPose(bodies.Player()->Body()).position;
        const Point now{pos.x,pos.z};
        const auto& mesh=avoiding?safe:walk;
        // Switch back to safe guidance as soon as we leave a damage zone.
        const bool escaped=!avoiding && !safe.Walkable(lastQuery) && safe.Walkable(now);
        if(escaped || Navigation::Distance(now,lastQuery)>(route.empty()?.05f:.30f) ||
           (!route.empty() && !mesh.AdvanceRoute(route,now)))Plan(bodies);
    }
};
