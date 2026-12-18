#include "../VanaheimEngine/PhysicsWorld.h"
#include <cassert>
#include <cmath>
#include <iostream>
#include <limits>
using namespace Physics;

int main(){
    for(int cycle=0;cycle<10;++cycle){
        World w;
        constexpr Id ballId=0x100000001ull;
        Settings floor;
        floor.halfX=floor.halfZ=5;
        assert(w.Add(1,floor,{{0,-.5f,0}}));
        Settings gate=floor;
        gate.halfY=.1f;
        gate.category=2;
        gate.trigger=true;
        assert(w.Add(2,gate,{{0,2,0}}));
        Settings ball;
        ball.shape=Shape::Sphere;
        ball.movable=true;
        assert(w.Add(ballId,ball,{{0,4,0}}));
        assert(!w.Add(ballId,ball,{}));
        Settings capsule=ball;
        capsule.shape=Shape::Capsule;
        assert(w.Add(4,capsule,{{2,4,0}}));
        Settings ghost=ball;
        ghost.mask=0;
        assert(w.Add(5,ghost,{{-2,4,0}}));
        Settings invalid=ball;
        invalid.radius=std::numeric_limits<float>::quiet_NaN();
        assert(!w.Add(6,invalid,{}));
        assert(!w.Add(6,ball,{{},0,0,0,0}));
        bool enter=false,stay=false,exit=false,contact=false;
        for(int i=0;i<180;++i){
            w.Step();
            for(auto e:w.Events()){
                assert(e.a!=5 && e.b!=5);
                if(e.a!=ballId && e.b!=ballId)continue;
                if(e.trigger){
                    assert(e.a==2 || e.b==2);
                    enter|=e.phase==Phase::Begin;
                    stay|=e.phase==Phase::Stay;
                    exit|=e.phase==Phase::End;
                }else if(e.phase==Phase::Begin)contact=true;
            }
        }
        assert(enter && stay && exit && contact);
        assert(std::abs(w.GetPose(ballId).position.y-.5f)<.03f);
        assert(std::abs(w.GetPose(4).position.y-1)<.03f);
        assert(w.GetPose(5).position.y<0);
        const Vec3 from{0,6,0},to{0,-2,0};
        const auto hit=w.Raycast(from,to);
        assert(hit && hit->id==ballId && hit->normal.y>.99f && std::abs(hit->fraction-.625f)<.01f);
        assert(w.Raycast(from,to,65535,0,true)->id==2);
        assert(!w.Raycast(from,to,2) && !w.Raycast(from,from));
        assert(w.Raycast(from,to,1,ballId)->id==1);
        assert(w.SetVelocity(ballId,{0,10,0}) && !w.SetVelocity(1,{}));
        w.Step();
        assert(w.Velocity(ballId).y>9);
        assert(w.Teleport(ballId,{{0,2,0}}));
        assert(w.Velocity(ballId).y==0);
        w.Step();
        w.Remove(ballId);
        w.Step();
        assert(!w.GetSettings(ballId) && w.Raycast(from,to)->id==1);
    }
    std::cout<<"Physics tests passed (10 worlds)\n";
}
