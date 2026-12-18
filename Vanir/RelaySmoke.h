#pragma once
#include "RelayRun.h"
#include "PlaySession.h"
#include <fstream>

// Drive the generated level through the normal fixed-step input path, without
// moving the player by hand or granting any progress from the test.
inline void TestRelayRun(GameObject& eye){
    auto require=[](bool pass,const char* why){if(!pass)throw std::runtime_error(why);};
    Scene sample;
    const auto id=AddRelayRun(sample,{0,0,0})->ObjectId();
    const auto gate=sample.GetObjectByName("Security gate")->ObjectId();
    const auto bytes=SceneSerializer{}.Snapshot(sample);
    const auto before=GameObject::LiveCount();
    auto play=PlaySession::Start(bytes,eye);
    const auto& goal=play->Bodies().Actions();
    const auto& hp=play->Bodies().Health();
    const auto& sim=play->Bodies().Simulation();
    auto step=[&](int count,float forward=0,float side=0,bool use=false){
        play->input.forward=forward;
        play->input.side=side;
        play->input.interact=use;
        for(int i=0;i<count;++i)play->Advance(1.f/60.f);
    };
    step(30);
    require(goal.Required()==2 && goal.Focus()==sample.GetObjectByName("Cell A")->ObjectId(),"Relay start");
    step(1,0,0,true);
    require(goal.Secured()==1 && !goal.Active(gate),"Relay first pickup");
    step(24,0,1);
    step(87,1);
    require(hp.Current()==75 && hp.Checkpoint(),"Relay checkpoint and damage");
    step(180);
    require(hp.Deaths()==1 && sim.GetPose(id).position.z<4 && goal.Secured()==1,"Relay lost progress on death");
    step(81,1);
    step(24,0,1);
    require(hp.Current()==100 && goal.Focus()==sample.GetObjectByName("Cell B")->ObjectId(),"Relay repair and aim");
    step(1,0,0,true);
    require(goal.Secured()==2 && !goal.Active(gate),"Relay second pickup");
    step(54,0,-1);
    step(36,1);
    step(1,0,0,true);
    require(goal.Active(gate) && !play->Complete(),"Relay console");
    step(30,0,1);
    step(110,1);
    require(play->Complete() && sim.GetPose(id).position.z>15.f,"Relay exit");
    const auto ticks=play->Ticks();
    play->Pause(true);
    play->Step();
    play->Advance(.1f);
    require(play->Ticks()==ticks && play->Complete(),"Relay timer advanced after finish");
    play.reset();
    require(GameObject::LiveCount()==before && SceneSerializer{}.Snapshot(sample)==bytes,"Relay changed source");
    auto fresh=PlaySession::Start(bytes,eye);
    const auto& again=fresh->Bodies().Actions();
    require(!fresh->Complete() && !again.Secured() && !again.Active(gate) && !fresh->Bodies().Health().Deaths()
        && fresh->World().GetObjectByName("Cell A") && fresh->World().GetObjectByName("Cell B"),"Relay restart");
    std::ofstream("smoke-relay.txt")<<"Relay passed. Cells 2/2, deaths 1, health restored, gate opened, finish tick "
        <<ticks<<", clock frozen, source unchanged and restart clean.\n";
}
