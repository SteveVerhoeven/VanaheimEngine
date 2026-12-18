#include "../VanaheimEngine/PhysicsWorld.h"
#include <cassert>
#include <cmath>
#include <iostream>

using namespace Physics;
int main(){
    Settings slab;
    slab.movable=slab.trigger=true;
    slab.mask=0;
    assert(FitBox(slab,{0,-.26f,32},{140,.25f,130},false));
    assert(slab.trigger && slab.movable && !slab.mask);
    assert(FitBox(slab,{0,-.26f,32},{140,.25f,130},true));
    assert(!slab.trigger && !slab.movable && slab.mask==65535);
    World w;
    assert(w.Add(1,slab,{}));
    const auto hit=w.Raycast({0,2,160},{0,-1,160});
    assert(hit && hit->id==1 && std::abs(hit->point.y+.01f)<.001f);
    assert(!w.Raycast({0,2,-100},{0,-1,-100}));
    Settings falling;
    falling.movable=true;
    falling.shape=Shape::Sphere;
    assert(w.Add(2,falling,{{2,3,-18}}));
    falling.shape=Shape::Box;
    assert(w.Add(3,falling,{{138,3,160}}));
    falling.shape=Shape::Capsule;
    assert(w.Add(4,falling,{{-138,3,-96}}));
    falling.shape=Shape::Sphere;
    assert(w.Add(5,falling,{{0,3,-100}}));
    for(int i=0;i<180;++i)w.Step();
    for(Id id:{2,3,4,5})std::cout<<id<<" Y="<<w.GetPose(id).position.y<<"\n";
    assert(std::abs(w.GetPose(2).position.y-.49f)<.03f);
    assert(std::abs(w.GetPose(3).position.y-.49f)<.03f);
    assert(std::abs(w.GetPose(4).position.y-.99f)<.03f);
    assert(w.GetPose(5).position.y<-10);
    assert(FitBox(slab,{3,2,0},{1,0,2},true));
    assert(slab.offsetY+slab.halfY==2 && slab.halfY==.125f);
    assert(!FitBox(slab,{},{0,1,1},true));
    // A yaw rotation must rotate the local center along with the box.
    assert(w.Add(6,slab,{{0,0,0},0,.70710678f,0,.70710678f}));
    const auto top=w.Raycast({0,3,-3},{0,1,-3});
    assert(top && top->id==6 && std::abs(top->point.y-2)<.001f);
    assert(!w.Raycast({3,3,0},{3,1,0}));
    std::cout<<"Offset, edge, planar floor and rotation checks passed\n";
}
