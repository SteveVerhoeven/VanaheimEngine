#pragma once
#include "PhysicsWorld.h"
#include <cmath>

namespace DiagnosticGeometry {
// Emit wire geometry in collider-local metres. Caller supplies the same
// scaled settings and pose used to create the solver's shape.
template<class Line>
void Collider(const Physics::Settings& s,Line line){
    using V=Physics::Vec3;
    if(s.shape==Physics::Shape::Box){
        for(float i:{-1.f,1.f})for(float j:{-1.f,1.f}){
            line(V{-s.halfX,i*s.halfY,j*s.halfZ},V{s.halfX,i*s.halfY,j*s.halfZ});
            line(V{i*s.halfX,-s.halfY,j*s.halfZ},V{i*s.halfX,s.halfY,j*s.halfZ});
            line(V{i*s.halfX,j*s.halfY,-s.halfZ},V{i*s.halfX,j*s.halfY,s.halfZ});
        }
        return;
    }
    const float h=s.shape==Physics::Shape::Capsule?s.height*.5f:0.f,r=s.radius;
    constexpr int n=32;
    constexpr float tau=6.283185307179586f;
    for(int i=0;i<n;++i){
        const float a=tau*i/n,b=tau*(i+1)/n;
        const float x=r*std::cos(a),z=r*std::sin(a),u=r*std::cos(b),v=r*std::sin(b);
        const float y=i<n/2?h:-h;
        line(V{x,h,z},V{u,h,v});
        if(h>0)line(V{x,-h,z},V{u,-h,v});
        line(V{x,z+y,0},V{u,v+y,0});
        line(V{0,z+y,x},V{0,v+y,u});
        if(h>0 && i%(n/4)==0)line(V{x,-h,z},V{x,h,z});
    }
}
}
