#include "../VanaheimEngine/PlayerHealth.h"
#include <cassert>
#include <iostream>

int main(){
    using namespace Physics;
    using Gameplay::Effect;
    for(bool reverse:{false,true}){
        World w;
        Pose start{{0,1,0}};
        CharacterMotor player(1,start,0,{});
        Gameplay::PlayerHealth health;
        health.Enable(100);
        if(reverse)assert(w.Add(1,player.Capsule(),start));
        Settings floor;
        floor.halfX=4;
        floor.halfZ=25;
        assert(w.Add(2,floor,{{0,-.5f,0}}));
        auto add=[&](Id id,float z,Gameplay::Zone zone){
            Settings s;
            s.trigger=true;
            s.halfX=2;
            assert(w.Add(id,s,{{0,.5f,z}}));
            health.Add(id,zone);
        };
        add(3,2,{Effect::Checkpoint});
        add(4,4,{Effect::Damage,25,.5f});
        add(5,6,{Effect::Heal,45,0});
        add(6,8,{Effect::Damage,100,0});
        add(7,8,{Effect::Heal,100,0});
        add(8,8,{Effect::Checkpoint});
        add(9,10,{Effect::Damage,100,0,false});
        add(10,12,{Effect::Damage,1,0});
        if(!reverse)assert(w.Add(1,player.Capsule(),start));
        auto step=[&](Command cmd=Command{}){
            const bool recovered=player.Drive(w,cmd);
            w.Step();
            player.AfterStep(w);
            health.Tick(w,player,recovered,cmd.reset);
        };
        auto move=[&](float z){
            assert(w.Teleport(1,{{0,.89f,z}}));
            step();
        };
        for(int i=0;i<60;++i)step();
        assert(player.Grounded());
        move(2);
        assert(health.Checkpoint()==3);
        move(4);
        assert(health.Current()==75);
        for(int i=0;i<29;++i)step();
        assert(health.Current()==75);
        step();
        assert(health.Current()==50);
        move(6);
        for(int i=0;i<70;++i)step();
        assert(health.Current()==95);
        move(10);
        assert(health.Current()==95);
        move(6);
        assert(health.Current()==100);
        move(8);
        assert(health.Respawned() && health.Deaths()==1 && health.Checkpoint()==3);
        assert(w.GetPose(1).position.z==2 && health.Current()==100 && w.Velocity(1).y==0);
        move(12);
        assert(health.Current()==99);
        assert(w.Teleport(1,{{0,-30,3}}));
        step();
        assert(w.GetPose(1).position.z==2 && health.Current()==100);
        Command reset;
        reset.reset=true;
        step(reset);
        assert(!health.Checkpoint() && w.GetPose(1).position.z==0);
        move(8);
        assert(w.GetPose(1).position.z==0 && health.Deaths()==2);
    }
    std::cout<<"Timed damage, entry, heal cap, checkpoint, death, fall and reset passed in both orders\n";
}
