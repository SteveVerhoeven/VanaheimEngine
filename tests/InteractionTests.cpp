#include "../VanaheimEngine/Interactions.h"
#include "../VanaheimEngine/CharacterMotor.h"
#include <cassert>
#include <iostream>

int main(){
    using namespace Gameplay;
    Physics::World w;
    Interactions actions;
    auto add=[&](Id id,Action kind,int channel,float x,float z){
        Physics::Settings s;
        s.trigger=kind==Action::Plate;
        assert(w.Add(id,s,{{x,1,z}}));
        actions.Register(id,{kind,3.f,3.f,channel},"Target");
    };
    auto player=Physics::CharacterMotor::Capsule();
    player.gravity=false;
    assert(w.Add(1,player,{{0,1,0}}));
    add(2,Action::Door,1,2,2);
    add(3,Action::Button,1,0,2);
    add(4,Action::Switch,1,4,2);
    add(5,Action::Pickup,0,2,4);
    add(6,Action::Door,1,6,2);
    add(7,Action::Plate,1,8,2);
    auto use=[&](float x,float z,bool press=true){
        actions.Tick(w,1,{x,1,z},{0,0,1},press);
    };
    use(0,-2);
    assert(actions.Prompt().empty() && !actions.Active(2));
    use(2,1);
    assert(actions.Collected()==0);
    use(0,0,false);
    assert(actions.Focus()==3 && actions.Prompt().find("[F]")!=std::string::npos);
    use(0,0);
    assert(actions.Active(2) && actions.Active(6) && w.GetPose(2).position.y==4);
    use(0,0);
    assert(actions.changed.empty() && actions.Active(2));
    use(2,1);
    use(2,1);
    assert(actions.Collected()==1 && !w.GetSettings(5));
    assert(w.Teleport(1,{{6,1,2}}));
    use(4,0);
    assert(actions.Active(2) && actions.Active(6) && actions.changed.empty());
    assert(w.Teleport(1,{{0,1,0}}));
    use(4,0);
    assert(!actions.Active(2) && !actions.Active(6));
    assert(w.Teleport(1,{{8,1,2}}));
    w.Step();
    use(8,0,false);
    assert(actions.Active(2) && actions.Active(6));
    add(8,Action::Door,0,10,2);
    use(10,0);
    assert(actions.Active(8));
    use(10,0);
    assert(actions.Focus()==0);
    std::cout<<"Reach, occlusion, grouped gates, blocked close, pickup, plate and direct door passed\n";
}
