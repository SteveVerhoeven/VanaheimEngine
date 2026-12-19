#pragma once
#include <cmath>

namespace ShadowVisibility {
// Orthographic DX11 shadow maps have w=1. Test the support interval of a
// world-space AABB against X and Y only. A caster behind the camera can still
// shadow a visible receiver, so camera visibility must never enter this test.
template<class Box, class Matrix>
bool Outside(const Box& box, const Matrix& projection, unsigned resolution)
{
    const auto& c=box.Center;
    const auto& e=box.Extents;
    if(!resolution || !(e.x>=0 && e.y>=0 && e.z>=0))return false;
    const auto& m=projection.m;
    if(m[0][3]!=0 || m[1][3]!=0 || m[2][3]!=0 || m[3][3]!=1)return false;
    bool outside=false;
    for(unsigned axis=0;axis<2;++axis){
        const float x=m[0][axis], y=m[1][axis], z=m[2][axis], t=m[3][axis];
        const float center=c.x*x+c.y*y+c.z*z+t;
        const float radius=e.x*std::abs(x)+e.y*std::abs(y)+e.z*std::abs(z);
        // Keep a full texel at the border plus headroom for FP32 cancellation.
        const float scale=std::abs(c.x*x)+std::abs(c.y*y)+std::abs(c.z*z)+std::abs(t)+radius;
        if(!std::isfinite(scale))return false;
        if(std::abs(center)>1.f+radius+2.f/resolution+scale*0.000004f)outside=true;
    }
    return outside;
}
}
