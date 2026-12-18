#include "Interactions.h"
#include <cmath>

namespace Gameplay {
void Interactions::Register(Id id,const Interaction& spec,const std::string& name){
    if(spec.enabled && id)nodes.emplace(id,Node{spec,name});
}
bool Interactions::Active(Id id) const {
    const auto it=nodes.find(id);
    return it!=nodes.end() && it->second.active;
}
std::string Interactions::Prompt() const {
    if(!focus)return {};
    const auto& node=nodes.at(focus);
    const char* verb="Use";
    switch(node.spec.action){
    case Action::Door: verb=node.active?"Close":"Open";break;
    case Action::Switch: verb="Toggle";break;
    case Action::Button: verb="Press";break;
    case Action::Pickup: verb="Pick up";break;
    case Action::Plate: return {};
    }
    return std::string("[F]  ")+verb+"  "+node.name;
}
bool Interactions::Activate(Physics::World& world,Id id){
    auto& source=nodes.at(id);
    const auto kind=source.spec.action;
    if(kind==Action::Pickup){
        world.Remove(id);
        source.active=true;
        changed.push_back(id);
        ++collected;
        feedback="Collected "+source.name;
        return true;
    }
    // Zero is a standalone door. Nonzero channels let controls operate a group.
    std::vector<Id> doors;
    bool allOpen=true;
    for(const auto& item:nodes){
        const auto& n=item.second;
        if(n.spec.action!=Action::Door || !world.GetSettings(item.first))continue;
        if(kind==Action::Door?id!=item.first:(!source.spec.channel || source.spec.channel!=n.spec.channel))continue;
        doors.push_back(item.first);
        allOpen=allOpen && n.active;
    }
    if(doors.empty()){
        feedback="No door linked to "+source.name;
        return false;
    }
    const bool open=kind==Action::Button || kind==Action::Plate || !allOpen;
    // Check the whole group before moving anything. Never lower a gate onto a body.
    for(Id door:doors){
        const auto& n=nodes.at(door);
        if(n.active!=open && !world.CanLift(door,open?n.spec.lift:-n.spec.lift)){
            feedback="Door blocked - clear the opening";
            return false;
        }
    }
    for(Id door:doors){
        auto& n=nodes.at(door);
        if(n.active==open)continue;
        auto pose=world.GetPose(door);
        pose.position.y+=open?n.spec.lift:-n.spec.lift;
        world.Teleport(door,pose);
        n.active=open;
        changed.push_back(door);
    }
    feedback=source.name+(open?"  /  Open":"  /  Closed");
    return true;
}
void Interactions::Tick(Physics::World& world,Id player,Physics::Vec3 eye,Physics::Vec3 forward,bool use){
    feedback.clear();
    changed.clear();
    focus=0;
    if(!player || nodes.empty() || !world.GetSettings(player))return;
    for(const auto& event:world.Events()){
        if(!event.trigger || event.phase!=Physics::Phase::Begin)continue;
        const Id other=event.a==player?event.b:event.b==player?event.a:0;
        const auto it=nodes.find(other);
        if(it!=nodes.end() && it->second.spec.action==Action::Plate && world.GetSettings(other))
            Activate(world,other);
    }
    // Query the first solid surface, including non-interactive obstructions.
    constexpr float maxRange=10.f;
    const Physics::Vec3 end{eye.x+forward.x*maxRange,eye.y+forward.y*maxRange,eye.z+forward.z*maxRange};
    const auto hit=world.Raycast(eye,end,65535,player);
    if(!hit)return;
    const auto it=nodes.find(hit->id);
    if(it==nodes.end())return;
    const auto& spec=it->second.spec;
    if(hit->fraction*maxRange>spec.reach || spec.action==Action::Plate ||
       (spec.action==Action::Door && spec.channel))return;
    focus=hit->id;
    if(use && Activate(world,focus))focus=0;
}
}
