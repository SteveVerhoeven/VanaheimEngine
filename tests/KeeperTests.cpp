#include "../Game/KeeperBehaviour.h"
#include "../Game/SignalStation.h"
#include <cassert>
#include <iostream>

int main(){
    using namespace Navigation;
    using Brain=Coldwatch::KeeperBrain;
    using State=Brain::State;
    Mesh mesh,blocked;
    Rect deck;
    std::vector<Rect> walls;
    Coldwatch::Layout([&](const char* name,District::V p,District::V size,District::V,Coldwatch::Role role){
        const Rect box{p.x-size.x*.5f,p.z-size.z*.5f,p.x+size.x*.5f,p.z+size.z*.5f};
        using R=Coldwatch::Role;
        if(std::string(name)=="Platform 07")deck=box;
        else if(role!=R::Checkpoint && role!=R::Heat && role!=R::Exit)walls.push_back(box);
    });
    assert(mesh.Build(deck,walls,.39f));
    walls.push_back({-2,7.5f,-1,8.5f});
    assert(blocked.Build(deck,walls,.39f));
    const Point home{1.72f,5.25f};
    Brain brain;
    brain.Reset(home,0);
    constexpr float dt=1.f/60;
    brain.Tick(dt,mesh,1,{0,0},true);
    assert(brain.Current()==State::Greet && !brain.Walking());
    brain.Tick(0,mesh,1,{},false);
    assert(brain.Current()==State::Greet);
    for(int i=0;i<60;++i)brain.Tick(dt,mesh,1,{},false);
    assert(brain.Current()==State::Watch && Distance(home,brain.Position())==0);
    for(int i=0;i<110;++i)brain.Tick(dt,mesh,1,{},false);
    assert(brain.Current()==State::Patrol && brain.Walking());
    auto stopped=brain.Position();
    brain.Tick(dt,blocked,2,{},false);
    assert(brain.Current()==State::Blocked && !brain.Walking());
    for(int i=0;i<130;++i)brain.Tick(dt,blocked,2,{},false);
    assert(Distance(stopped,brain.Position())==0);
    brain.Tick(dt,mesh,3,{},false);
    assert(brain.Current()==State::Patrol);
    stopped=brain.Position();
    brain.Tick(dt,mesh,3,{0,0},true);
    assert(brain.Current()==State::Greet && Distance(stopped,brain.Position())==0);
    bool reached=false,returning=false;
    for(int i=0;i<1200;++i){
        const auto before=brain.Position();
        brain.Tick(dt,mesh,3,{},false);
        assert(mesh.Clear(before,brain.Position()) && Distance(before,brain.Position())<.02001f);
        reached|=Distance(brain.Position(),{-1.72f,8.f})<.001f;
        returning|=brain.Current()==State::Return;
        if(returning && brain.Current()==State::Watch)break;
    }
    assert(reached && returning && Distance(home,brain.Position())==0);
    brain.Reset(home,0);
    assert(brain.Current()==State::Watch && brain.Yaw()==0 && !brain.Walking());
    const auto stride=Coldwatch::KeeperStride();
    assert(stride.tracks.size()==9);
    for(const auto& track:stride.tracks){
        const auto start=Skeletal::Sample(track,0),end=Skeletal::Sample(track,1);
        for(int i=0;i<4;++i)assert(std::abs(start[i]-end[i])<.00001f);
    }
    assert(Skeletal::Sample(stride.tracks[1],0)[0]*Skeletal::Sample(stride.tracks[5],0)[0]<0);
    std::cout<<"Keeper passed. Greet, lost sight, blocked, replan, interrupt, patrol, return, reset and stride.\n";
}
