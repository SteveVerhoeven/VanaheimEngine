#include "../Vanir/PrimitiveGeometry.h"
#include <cassert>
using namespace Blockout;
Point delta(Point a,Point b){return {a.x-b.x,a.y-b.y,a.z-b.z};}
float dot(Point a,Point b){return a.x*b.x+a.y*b.y+a.z*b.z;}
int main(){
    const unsigned triangles[]={12,528,96,576,48,4,4,48};
    for(int k=0;k<Count;k++){
        auto g=Generate(Shape(k));
        assert(g.indices.size()==3*triangles[k]);
        for(const auto& v:g.vertices){
            assert(std::abs(dot(v.normal,v.normal)-1)<.00001f);
            assert(std::abs(v.position.x)<=.5f && std::abs(v.position.z)<=.5f);
            assert(std::abs(v.position.y)<=(k==Capsule?1.f:.5f));
            assert(v.u>=0 && v.u<=1 && v.v>=0 && v.v<=1);
        }
        for(size_t i=0;i<g.indices.size();i+=3){
            auto a=g.vertices.at(g.indices[i]);
            auto b=delta(g.vertices.at(g.indices[i+1]).position,a.position);
            auto c=delta(g.vertices.at(g.indices[i+2]).position,a.position);
            assert(dot({b.y*c.z-b.z*c.y,b.z*c.x-b.x*c.z,b.x*c.y-b.y*c.x},a.normal)>1.e-6f);
        }
    }
    assert(Snap(-.75f,.5f)==-1 && Snap(.8f,.5f)==1 && Snap(.8f,0)==.8f);
}
