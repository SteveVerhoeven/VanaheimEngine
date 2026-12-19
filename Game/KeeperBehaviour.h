#pragma once
#include "NavigationMesh.h"
#include "Skeleton.h"

namespace Coldwatch {
// Play-only decision state. A sight test is supplied by the host, so movement
// and perception can also be exercised without the renderer or physics SDK.
class KeeperBrain {
    using Point=Navigation::Point;
    static constexpr float tau=6.28318530718f;
public:
    enum class State {Watch,Patrol,Greet,Return,Blocked};
    static constexpr float Speed=1.2f;
private:
    Point home{},post{},position{};
    Navigation::Path route;
    size_t next=0;
    State state=State::Watch;
    float wait=1.f,yaw=0;
    bool returning=false,walking=false;
    unsigned revision=0;

    float Face(Point point,float dt){
        const float dx=point.x-position.x,dz=point.z-position.z;
        if(std::hypot(dx,dz)<.001f)return 0;
        // The glTF character faces local -Z after the handedness conversion.
        const float turn=std::remainder(std::atan2(-dx,-dz)-yaw,tau);
        yaw=std::remainder(yaw+std::clamp(turn,-5.f*dt,5.f*dt),tau);
        return std::abs(turn);
    }
public:
    void Reset(Point origin,float heading){
        *this=KeeperBrain{};
        home=position=origin;
        post={origin.x-3.44f,origin.z+2.75f};
        yaw=heading;
    }
    Point Position() const {return position;}
    float Yaw() const {return yaw;}
    bool Walking() const {return walking;}
    State Current() const {return state;}
    const char* Label() const {
        switch(state){
        case State::Greet:return "Greet";
        case State::Patrol:return "Patrol";
        case State::Return:return "Return";
        case State::Blocked:return "Blocked";
        default:return "Watch";
        }
    }
    void Tick(float dt,const Navigation::Mesh& mesh,unsigned generation,Point player,bool visible){
        if(!(dt>0) || !std::isfinite(dt))return;
        walking=false;
        if(visible){
            state=State::Greet;
            route.clear();
            Face(player,dt);
            return;
        }
        if(state==State::Greet){
            state=State::Watch;
            wait=1.25f;
        }
        if(generation!=revision){
            revision=generation;
            route.clear();
            if(state==State::Blocked)wait=0;
        }
        if(wait>0){wait-=dt;return;}
        if(route.empty()){
            route=mesh.Find(position,returning?home:post);
            next=1;
            if(route.size()<2){
                state=State::Blocked;
                wait=1;
                return;
            }
        }
        state=returning?State::Return:State::Patrol;
        const Point goal=route[next];
        const float distance=Navigation::Distance(position,goal);
        if(Face(goal,dt)>.3f)return;
        const float travel=(std::min)(Speed*dt,distance);
        if(travel>0){
            position.x+=(goal.x-position.x)*(travel/distance);
            position.z+=(goal.z-position.z)*(travel/distance);
            walking=true;
        }
        if(travel>=distance){
            position=goal;
            if(++next==route.size()){
                returning=!returning;
                route.clear();
                state=State::Watch;
                wait=1.5f;
            }
        }
    }
};

// One second per two steps at the Keeper's 1.2 m/s patrol pace.
// The original glTF stays unchanged. Only the station copy gets this clip.
inline Skeletal::Clip KeeperStride(){
    Skeletal::Clip clip;
    clip.name="Keeper patrol";
    clip.duration=1;
    auto joint=[&](int bone,int path)->Skeletal::Track&{
        auto& track=clip.tracks.emplace_back();
        track.bone=bone;
        track.path=path;
        return track;
    };
    auto& hips=joint(0,Skeletal::Translation);
    for(int i=0;i<=24;++i){
        const float t=static_cast<float>(i)/24.f;
        const float cycle=6.28318530718f*t;
        hips.keys.push_back({t,{.018f*std::sin(cycle),.90f-.025f*std::cos(2*cycle),0,0}});
    }
    // Thigh, shin, foot and opposite arm. Flex the knee in the swing phase.
    for(int side=0;side<2;++side){
        const int base=3+side*3;
        for(int bone:{base,base+1,base+2,9+side*3}){
            auto& channel=joint(bone,Skeletal::Rotation);
            for(int i=0;i<=24;++i){
                const float t=static_cast<float>(i)/24.f;
                const float phase=6.28318530718f*t+3.14159265f*static_cast<float>(side);
                const float swing=std::cos(phase);
                const float knee=.07f+.62f*(std::max)(0.f,-std::sin(phase));
                const float hip=-.37f*swing-.48f*knee;
                const float angle=bone==base?hip:bone==base+1?knee:bone==base+2?-hip-knee:.26f*swing;
                channel.keys.push_back({t,{std::sin(.5f*angle),0,0,std::cos(.5f*angle)}});
            }
        }
    }
    return clip;
}
}
