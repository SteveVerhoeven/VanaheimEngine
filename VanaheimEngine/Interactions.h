#pragma once
#include "PhysicsWorld.h"
#include <map>
#include <string>

namespace Gameplay {
using Id=Physics::Id;
enum class Action { Door, Button, Switch, Pickup, Plate, Finish };
inline bool UsesTrigger(Action action){return action==Action::Plate || action==Action::Finish;}
struct Interaction {
    Action action=Action::Door;
    float reach=3.f, lift=3.f;
    int channel=0;
    bool enabled=true;
};

// Authored data is copied once. All changes below last only as long as Play.
class Interactions {
    struct Node {Interaction spec; std::string name; bool active=false;};
    std::map<Id,Node> nodes;
    // A finish trigger opts one channel into an objective for this Play copy.
    Id finish=0,target=0;
    int channel=0;
    unsigned required=0,secured=0;
    bool complete=false;
    void UpdateTarget();
    Id focus=0;
    unsigned collected=0;
    std::string feedback;
    bool Activate(Physics::World& world,Id id);
public:
    void Register(Id id,const Interaction& spec,const std::string& name);
    void PrepareObjective();
    bool HasObjective() const {return finish!=0;}
    bool Complete() const {return complete;}
    unsigned Required() const {return required;}
    unsigned Secured() const {return secured;}
    Id Target() const {return target;}
    std::string Objective() const;
    void Tick(Physics::World& world,Id player,Physics::Vec3 eye,Physics::Vec3 forward,bool use);
    bool Empty() const {return nodes.empty();}
    Id Focus() const {return focus;}
    unsigned Collected() const {return collected;}
    bool Active(Id id) const;
    std::string Prompt() const;
    const std::string& Feedback() const {return feedback;}
    // Consume on the same tick to synchronize scene transforms and removals.
    std::vector<Id> changed;
};
}
