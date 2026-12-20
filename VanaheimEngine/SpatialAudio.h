#pragma once
#include <algorithm>
#include <cmath>

namespace SpatialAudio {
struct Point { float x=0,y=0,z=0; };
struct Listener { Point position; float yaw=0; };
struct Source { Point position; float radius=12,level=1; };
struct Stereo { float left=0,right=0; };

// Apply the bus after panning. A paused mix can be refreshed without
// moving the listener, replaying interactions or advancing the simulation.
inline Stereo Mix(Stereo dry,float level,bool muted){
    if(muted || !std::isfinite(level))return {};
    const float volume=std::clamp(level,0.f,1.f);
    return {dry.left*volume,dry.right*volume};
}

// Left-handed world, +Z forward. Keep sources directly overhead centered.
// Equal-power stereo with a small crossfeed for headphone listening.
inline Stereo Pan(const Listener& ear,const Source& source){
    const float x=source.position.x-ear.position.x;
    const float y=source.position.y-ear.position.y;
    const float z=source.position.z-ear.position.z;
    const float d=std::sqrt(x*x+y*y+z*z);
    if(!std::isfinite(source.radius) || !(d<source.radius) || !std::isfinite(ear.yaw) || !std::isfinite(source.level))return {};
    const float lateral=(x*std::cos(ear.yaw)-z*std::sin(ear.yaw))/(std::max)(d,1.f);
    const float pan=.92f*std::clamp(lateral,-1.f,1.f);
    const float fade=1.f-d/source.radius;
    const float gain=std::clamp(source.level,0.f,1.f)*fade*fade;
    return {gain*std::sqrt(.5f-.5f*pan),gain*std::sqrt(.5f+.5f*pan)};
}
}
