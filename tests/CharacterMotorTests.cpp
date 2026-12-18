#include "../VanaheimEngine/CharacterMotor.h"
#include <cassert>
#include <iostream>
using namespace Physics;

int main(){
    for(bool playerFirst:{false,true}){
        World world;
        Pose start{{0,1,0}};
        CharacterMotor player(1,start,0,{});
        if(playerFirst)assert(world.Add(1,player.Capsule(),start));
        Settings floor;
        floor.halfX=floor.halfZ=10;
        assert(world.Add(2,floor,{{0,-.5f,0}}));
        Settings wall;
        wall.halfX=3;
        wall.halfY=2;
        assert(world.Add(3,wall,{{0,2,5}}));
        wall.trigger=true;
        assert(world.Add(4,wall,{{0,2,2}}));
        if(!playerFirst)assert(world.Add(1,player.Capsule(),start));
        auto tick=[&](Command cmd){
            player.Drive(world,cmd);
            world.Step();
            player.AfterStep(world);
        };
        for(int i=0;i<120;++i)tick({});
        assert(player.Grounded());
        Command cmd;
        cmd.forward=cmd.side=1;
        tick(cmd);
        auto v=world.Velocity(1);
        assert(std::abs(std::hypot(v.x,v.z)-4)<.01f);
        cmd.side=0;
        cmd.sprint=true;
        tick(cmd);
        assert(std::abs(world.Velocity(1).z-6.4f)<.01f);
        bool crossed=false;
        for(int i=0;i<90;++i){
            tick(cmd);
            for(auto e:world.Events())if(e.trigger && e.phase==Phase::End)crossed=true;
        }
        const float stopped=world.GetPose(1).position.z;
        assert(crossed && stopped>4 && stopped<4.3f && player.Grounded());
        cmd.jump=true;
        tick(cmd);
        assert(!player.Grounded() && world.Velocity(1).y>4);
        for(int i=0;i<35;++i)tick(cmd);
        assert(world.Velocity(1).y<0 && !player.Grounded());
        for(int i=0;i<70;++i)tick({});
        assert(player.Grounded());
        cmd={};
        cmd.reset=true;
        tick(cmd);
        assert(std::abs(world.GetPose(1).position.z)<.001f);
        cmd={};
        cmd.lookX=1.57079633f;
        cmd.forward=1;
        tick(cmd);
        assert(world.Velocity(1).x>3.9f);
        std::cout<<"Wall stop Z="<<stopped<<" movement tests passed\n";
    }
}
