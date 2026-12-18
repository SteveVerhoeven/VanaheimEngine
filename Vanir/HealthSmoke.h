#pragma once
#include "RecoveryCourse.h"
#include "PlaySession.h"
#include <fstream>

inline void TestHealth(GameObject& eye){
    auto require=[](bool pass,const char* why){if(!pass)throw std::runtime_error(why);};
    Scene sample;
    auto* player=AddRecoveryCourse(sample,{0,0,0});
    const auto id=player->ObjectId();
    auto* strip=sample.GetObjectByName("Heat strip");
    const auto saved=Components::CaptureAll(*strip);
    require(Components::zone.Remove(*strip),"Remove effect zone");
    Components::RestoreAll(*strip,saved);
    require(Components::CaptureAll(*strip)==saved,"Restore effect zone");
    const auto bytes=SceneSerializer{}.Snapshot(sample);
    const auto before=GameObject::LiveCount();
    auto play=PlaySession::Start(bytes,eye);
    const auto& hp=play->Bodies().Health();
    auto& world=play->Bodies().Simulation();
    auto step=[&](int count,float forward=0.f){
        play->input.forward=forward;
        for(int i=0;i<count;++i)play->Advance(1.f/60.f);
    };
    step(40);
    require(hp.Maximum()==100 && hp.Current()==100 && !hp.Checkpoint(),"Initial player health");
    step(30,1);
    require(hp.Checkpoint()==sample.GetObjectByName("Checkpoint")->ObjectId(),"Missed checkpoint");
    step(45,1);
    require(hp.Current()==75,"Initial damage");
    play->Pause(true);
    const auto pausedAt=play->Ticks();
    step(90);
    require(play->Ticks()==pausedAt && hp.Current()==75,"Health changed during pause");
    play->Pause(false);
    step(60);
    require(hp.Current()==50,"Repeated damage");
    step(45,1);
    require(hp.Current()==75,"Healing entry");
    step(60);
    require(hp.Current()==100,"Healing cap");
    step(45,1);
    const float z=world.GetPose(id).position.z;
    require(hp.Deaths()==1 && hp.Current()==100 && z>.5f && z<3.f,"Checkpoint respawn");
    play->input.reset=true;
    step(1);
    require(!hp.Checkpoint() && std::abs(world.GetPose(id).position.z)<.01f,"Manual reset");
    play.reset();
    require(GameObject::LiveCount()==before && SceneSerializer{}.Snapshot(sample)==bytes,"Health changed source");
    auto restart=PlaySession::Start(bytes,eye);
    const auto& fresh=restart->Bodies().Health();
    require(fresh.Current()==100 && !fresh.Checkpoint() && !fresh.Deaths(),"Health state leaked between sessions");
    std::ofstream("smoke-health.txt")<<"Health, checkpoint, walking, damage, pause, healing, respawn, reset and restart passed.\n";
}
