#include "Interactions.h"
#include <stdexcept>

namespace Gameplay {
void Interactions::Register(Id id,const Interaction& spec,const std::string& name){
    if(spec.enabled && id)nodes.emplace(id,Node{spec,name});
}
void Interactions::PrepareObjective(){
    finish=target=0;
    required=secured=0;
    channel=0;
    complete=false;
    for(const auto& item:nodes){
        const auto& spec=item.second.spec;
        if(spec.action!=Action::Finish)continue;
        if(finish)throw std::runtime_error("Play supports one enabled Finish zone per scene.");
        if(spec.channel<=0)throw std::runtime_error("Set a positive channel on the Finish zone.");
        finish=item.first;
        channel=spec.channel;
    }
    if(!finish)return;
    bool door=false,control=false;
    for(const auto& item:nodes){
        const auto& spec=item.second.spec;
        if(spec.channel!=channel)continue;
        if(spec.action==Action::Pickup)++required;
        if(spec.action==Action::Door)door=true;
        if(spec.action==Action::Button || spec.action==Action::Switch || spec.action==Action::Plate)
            control=true;
    }
    if(!required)throw std::runtime_error("Add a Pickup on the Finish zone channel.");
    if(door && !control)throw std::runtime_error("The objective door needs a button, switch or plate on its channel.");
    UpdateTarget();
}

void Interactions::UpdateTarget(){
    if(!finish || complete)return;
    Id control=0;
    bool closed=false;
    for(const auto& item:nodes){
        const auto& n=item.second;
        if(n.spec.channel!=channel)continue;
        const auto kind=n.spec.action;
        if(kind==Action::Pickup && !n.active){target=item.first;return;}
        if(kind==Action::Door && !n.active)closed=true;
        if(!control && (kind==Action::Button || kind==Action::Switch || kind==Action::Plate))
            control=item.first;
    }
    target=closed?control:finish;
}

std::string Interactions::Objective() const {
    if(!finish)return {};
    if(complete)return "Run complete";
    const auto& n=nodes.at(target);
    const auto kind=n.spec.action;
    const char* verb=kind==Action::Pickup?"Collect ":kind==Action::Finish?"Reach ":
        kind==Action::Plate?"Step on ":"Use ";
    return std::to_string(secured)+" / "+std::to_string(required)+"    "+verb+n.name;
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
    case Action::Plate: case Action::Finish: return {};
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
        if(finish && source.spec.channel==channel){
            ++secured;
            UpdateTarget();
        }
        feedback="Collected "+source.name;
        return true;
    }
    if(finish && source.spec.channel==channel && secured<required){
        feedback="Locked   /   "+Objective();
        return false;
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
    UpdateTarget();
    feedback=source.name+(open?"  /  Open":"  /  Closed");
    return true;
}
void Interactions::Tick(Physics::World& world,Id player,Physics::Vec3 eye,Physics::Vec3 forward,bool use){
    feedback.clear();
    changed.clear();
    focus=0;
    if(complete || !player || nodes.empty() || !world.GetSettings(player))return;
    bool atFinish=false,entered=false;
    for(const auto& event:world.Events()){
        if(!event.trigger || event.phase==Physics::Phase::End)continue;
        const Id other=event.a==player?event.b:event.b==player?event.a:0;
        if(finish && other==finish){
            atFinish=true;
            entered=event.phase==Physics::Phase::Begin;
        }
        if(event.phase!=Physics::Phase::Begin)continue;
        const auto it=nodes.find(other);
        if(it!=nodes.end() && it->second.spec.action==Action::Plate && world.GetSettings(other))
            Activate(world,other);
    }
    if(atFinish){
        if(target==finish){
            complete=true;
            target=0;
            nodes.at(finish).active=true;
            feedback="Run complete";
            return;
        }
        if(entered)feedback="Exit locked   /   "+Objective();
    }
    // Query the first solid surface, including non-interactive obstructions.
    constexpr float maxRange=10.f;
    const Physics::Vec3 end{eye.x+forward.x*maxRange,eye.y+forward.y*maxRange,eye.z+forward.z*maxRange};
    const auto hit=world.Raycast(eye,end,65535,player);
    if(!hit)return;
    const auto it=nodes.find(hit->id);
    if(it==nodes.end())return;
    const auto& spec=it->second.spec;
    if(hit->fraction*maxRange>spec.reach || UsesTrigger(spec.action) ||
       (spec.action==Action::Door && spec.channel))return;
    focus=hit->id;
    if(use && Activate(world,focus))focus=0;
}
}
