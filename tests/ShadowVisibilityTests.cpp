#include "ShadowVisibility.h"
#include <cassert>
#include <iostream>
#include <limits>
#include <random>

struct Vector { float x,y,z; };
struct Box { Vector Center,Extents; };
struct Matrix { float m[4][4]={{1,0,0,0},{0,1,0,0},{0,0,1,0},{0,0,0,1}}; };

int main(){
    using ShadowVisibility::Outside;
    Matrix p;
    Box b{{2,0,0},{1,1,1}};
    assert(!Outside(b,p,2048)); // touches the right edge
    b.Center.x=2.0005f;
    assert(!Outside(b,p,2048));
    b.Center.x=2.01f;
    assert(Outside(b,p,2048));
    b.Center.x=-2.01f;
    assert(Outside(b,p,2048));
    assert(!Outside(b,p,0));
    p.m[3][0]=1;
    assert(!Outside(b,p,2048));
    b.Center={0,0,10000};
    assert(!Outside(b,p,2048)); // depth alone cannot exclude a caster
    b.Center.y=-4;
    assert(Outside(b,p,2048));
    p.m[2][3]=1;
    assert(!Outside(b,p,2048));
    p=Matrix{};
    b.Extents.x=-1;
    assert(!Outside(b,p,2048));
    b.Extents.x=std::numeric_limits<float>::quiet_NaN();
    assert(!Outside(b,p,2048));

    // Independent eight-corner oracle for arbitrary rotated or scaled axes.
    std::mt19937 rng(99);
    std::uniform_real_distribution<float> next(-1,1);
    unsigned rejected=0;
    for(int i=0;i<50000;++i){
        b={{next(rng)*30,next(rng)*30,next(rng)*30},
           {std::abs(next(rng)*8),std::abs(next(rng)*8),std::abs(next(rng)*8)}};
        for(auto& row:p.m)for(int j=0;j<2;++j)row[j]=next(rng);
        if(!Outside(b,p,2048))continue;
        ++rejected;
        bool separated=false;
        for(int axis=0;axis<2;++axis){
            bool left=true,right=true;
            for(int mask=0;mask<8;++mask){
                const double x=double(b.Center.x)+(mask&1?1:-1)*b.Extents.x;
                const double y=double(b.Center.y)+(mask&2?1:-1)*b.Extents.y;
                const double z=double(b.Center.z)+(mask&4?1:-1)*b.Extents.z;
                double v=x*p.m[0][axis]+y*p.m[1][axis]+z*p.m[2][axis]+p.m[3][axis];
                left &= v < -1;
                right &= v > 1;
            }
            separated |= left || right;
        }
        assert(separated);
    }
    assert(rejected>10000 && rejected<50000);
    std::cout<<"Shadow bounds passed for 50000 boxes, "<<rejected<<" safely rejected.\n";
}
