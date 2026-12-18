#pragma once
#include "InteractionBay.h"
#include "PlaySession.h"
#include <fstream>

inline void TestInteractions(GameObject& eye){
    auto require=[](bool pass,const char* why){if(!pass)throw std::runtime_error(why);};
    Scene sample;
    const auto playerId=AddInteractionBay(sample,{0,0,0})->ObjectId();
    const auto gateId=sample.GetObjectByName("Lift gate")->ObjectId();
    const auto itemId=sample.GetObjectByName("Power cell")->ObjectId();
    const auto buttonId=sample.GetObjectByName("Gate button")->ObjectId();
    const auto bytes=SceneSerializer{}.Snapshot(sample);
    const auto before=GameObject::LiveCount();
    auto play=PlaySession::Start(bytes,eye);
    const auto& actions=play->Bodies().Actions();
    auto& sim=play->Bodies().Simulation();
    auto step=[&](bool use=false){play->input.interact=use;play->Advance(1.f/60.f);};
    auto move=[&](float x,float z){
        require(sim.Teleport(playerId,{{x,.90f,z}}),"Player teleport failed");
        step();
    };
    for(int i=0;i<30;++i)step();
    require(actions.Focus()==buttonId && !actions.Prompt().empty(),"Missing interaction prompt");
    play->input.interact=true;
    play->Pause(true);
    play->Step();
    require(!actions.Active(gateId),"Paused input was consumed");
    play->Pause(false);
    move(0,-1.5f);
    step(true);
    require(!actions.Focus() && !actions.Active(gateId),"Button beyond reach");
    move(1.7f,1.9f);
    step(true);
    require(!actions.Collected() && !actions.Active(gateId),"Used through a closed gate");
    move(0,0);
    step(true);
    require(actions.Active(gateId) && sim.GetPose(gateId).position.y>4.f,"Button did not lift gate");
    move(3.4f,0);
    play->input.interact=true;
    play->Advance(3.f/60.f);
    require(!actions.Active(gateId) && !play->input.interact,"Switch consumed repeatedly");
    step(true);
    require(actions.Active(gateId),"Switch failed to reopen");
    move(1.7f,1.9f);
    require(actions.Focus()==itemId,"Pickup not reachable through open gate");
    play->Inspect(play->World().GetObjectByName("Power cell"));
    step(true);
    step(true);
    require(actions.Collected()==1 && !sim.GetSettings(itemId) && !play->selected &&
        !play->World().GetObjectByName("Power cell"),"Pickup lifetime or repeat");
    play.reset();
    require(GameObject::LiveCount()==before && SceneSerializer{}.Snapshot(sample)==bytes,"Interaction changed the source");
    auto restart=PlaySession::Start(bytes,eye);
    require(!restart->Bodies().Actions().Collected() && restart->Bodies().Simulation().GetSettings(itemId) &&
        restart->Bodies().Simulation().GetPose(gateId).position.y<2.f,"Interaction state leaked to next Play");
    std::ofstream("smoke-interaction.txt")<<"Prompt, pause, range, occlusion, button, switch, single input, pickup, Stop and restart passed.\n";
}
