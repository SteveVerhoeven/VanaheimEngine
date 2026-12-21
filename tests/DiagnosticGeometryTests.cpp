#include "../Vanir/DiagnosticGeometry.h"
#include <cassert>
#include <algorithm>
#include <iostream>
using namespace Physics;
int main(){
    for(const auto shape:{Shape::Box,Shape::Sphere,Shape::Capsule}){
        Settings s; s.shape=shape; s.halfX=2; s.halfY=3; s.halfZ=4;
        s.radius=.75f; s.height=2;
        Vec3 extent{}; unsigned lines=0;
        DiagnosticGeometry::Collider(s,[&](Vec3 a,Vec3 b){
            ++lines;
            for(const auto p:{a,b}){
                assert(std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z));
                extent.x=std::max(extent.x,std::abs(p.x));
                extent.y=std::max(extent.y,std::abs(p.y));
                extent.z=std::max(extent.z,std::abs(p.z));
            }
        });
        const auto close=[](float a,float b){return std::abs(a-b)<.0001f;};
        assert(lines>0);
        if(shape==Shape::Box){assert(lines==12 && close(extent.x,2) && close(extent.y,3) && close(extent.z,4));}
        else {assert(close(extent.x,s.radius) && close(extent.z,s.radius) &&
                    close(extent.y,s.radius+(shape==Shape::Capsule?s.height*.5f:0)));}
    }
    const auto ring=DiagnosticGeometry::SpotBoundary(10,.6f);
    assert(std::abs(ring.axial-6)<.0001f && std::abs(ring.radius-8)<.0001f);
    assert(std::abs(std::hypot(ring.axial,ring.radius)-10)<.0001f);
    assert(DiagnosticGeometry::SpotBoundary(-1,.6f).radius==0);
    std::cout<<"Collider geometry matches box, sphere and capsule dimensions\n";
}
