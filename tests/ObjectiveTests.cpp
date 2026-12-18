#include "../VanaheimEngine/Interactions.h"
#include "../VanaheimEngine/CharacterMotor.h"
#include <cassert>
#include <iostream>
#include <stdexcept>

int main(){
    using namespace Gameplay;
    auto spec=[](Action kind,int channel=7){return Interaction{kind,3,3,channel};};
    auto invalid=[](Interactions& a){
        try{a.PrepareObjective();}catch(const std::runtime_error&){return true;}
        return false;
    };
    Interactions bad;
    bad.Register(1,spec(Action::Finish),"Exit");
    assert(invalid(bad));
    bad.Register(2,spec(Action::Pickup),"Key");
    bad.Register(3,spec(Action::Door),"Door");
    assert(invalid(bad));
    bad.Register(4,spec(Action::Button),"Button");
    assert(!invalid(bad));
    bad.Register(5,spec(Action::Finish),"Exit B");
    assert(invalid(bad));

    Physics::World w;
    Interactions a;
    auto add=[&](Id id,Action kind,int channel=7){
        Physics::Settings body;
        body.trigger=UsesTrigger(kind);
        assert(w.Add(id,body,{{float(id)*2.f,1,2}}));
        a.Register(id,spec(kind,channel),"Node");
    };
    auto capsule=Physics::CharacterMotor::Capsule();
    capsule.gravity=false;
    assert(w.Add(1,capsule,{{0,1,0}}));
    add(2,Action::Pickup);
    add(3,Action::Pickup);
    add(4,Action::Pickup,99);
    add(5,Action::Switch);
    add(6,Action::Door);
    add(7,Action::Finish);
    add(8,Action::Plate);
    a.PrepareObjective();
    auto use=[&](Id id){
        w.Step();
        a.Tick(w,1,{float(id)*2.f,1,0},{0,0,1},true);
    };
    auto enter=[&](Id id){
        assert(w.Teleport(1,{{float(id)*2.f,1,2}}));
        use(0);
    };
    assert(a.Target()==2 && a.Required()==2);
    enter(7);
    assert(!a.Complete() && !a.Feedback().empty());
    use(3);
    use(4);
    use(5);
    assert(!a.Active(6) && a.Collected()==2 && a.Secured()==1 && a.Target()==2);
    enter(8);
    assert(!a.Active(6));
    use(2);
    assert(a.Secured()==2 && a.Target()==5);
    enter(7);
    assert(!a.Complete());
    enter(8);
    assert(a.Active(6) && a.Target()==7);
    use(5);
    assert(!a.Active(6) && a.Target()==5);
    use(5);
    assert(a.Active(6) && !a.Complete());
    enter(7);
    assert(a.Complete() && !a.Target() && a.Active(7));
    use(5);
    assert(a.Active(6) && a.Feedback().empty());
    std::cout<<"Invalid objectives, channel isolation, locks, out-of-order pickups, reopening and completion passed\n";
}
