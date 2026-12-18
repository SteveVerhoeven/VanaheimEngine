#pragma once
#include "InteractionBay.h"

// A compact integration fixture built entirely out of editable scene components.
inline GameObject* AddRelayRun(Scene& scene,DirectX::XMFLOAT3 origin){
    using V=District::V;
    using Action=Gameplay::Action;
    using Effect=Gameplay::Effect;
    const V steel{.14f,.22f,.29f},slate{.055f,.095f,.13f},cyan{.04f,.93f,.96f};
    const V amber{1.f,.56f,.03f},white{.6f,.87f,.95f},blue{.04f,.33f,1.f};
    const auto initial=scene.GetObjects().size();
    auto block=[&](const char* name,V p,V size,V color,float glow=0.f){
        return PlaceCourseBlock(scene,origin,name,p,size,color,glow);
    };
    auto link=[](GameObject* obj,Action kind){
        auto& spec=Components::interaction.Attach(*obj,true)->settings;
        spec.action=kind;
        spec.channel=85;
        spec.lift=3.6f;
    };
    auto pad=[&](const char* name,V p,float width,V color){
        auto* obj=block(name,p,{width,.08f,1.3f},color,.85f);
        auto& body=Components::physicsBody.Find(*obj)->settings;
        body.trigger=true;
        body.halfY=.25f;
        body.offsetY=.21f;
        return obj;
    };
    try{
        block("Relay deck",{0,-.2f,8},{7,.4f,21},steel);
        for(float side:{-1.f,1.f}){
            const bool west=side<0;
            block(west?"West rail":"East rail",{3.45f*side,.42f,8},{.1f,.84f,21},slate);
            block(west?"West guide":"East guide",{3.45f*side,.86f,8},{.12f,.04f,21},white,.5f);
            const float x=1.6f*side,z=west?2.5f:10.f;
            block(west?"First plinth":"Second plinth",{x,.61f,z},{.78f,1.22f,.78f},slate);
            block(west?"First socket":"Second socket",{x,1.25f,z},{.84f,.06f,.84f},cyan,.45f);
            link(block(west?"Cell A":"Cell B",{x,1.6f,z},{.42f,.64f,.42f},cyan,1.3f),Action::Pickup);
            block(west?"West bulkhead":"East bulkhead",{2.35f*side,1.65f,13},{2.3f,3.3f,.48f},steel);
            block(west?"West beacon":"East beacon",{1.4f*side,1.65f,16.5f},{.16f,3.3f,.16f},white,1.2f);
        }
        Components::zone.Attach(*pad("Safe point",{0,.04f,3.5f},6.7f,blue),true)->settings={Effect::Checkpoint};
        Components::zone.Attach(*pad("Live conduit",{0,.04f,5.8f},6.7f,{1.f,.055f,.01f}),true)->settings={Effect::Damage,25,1.f};
        Components::zone.Attach(*pad("Repair pad",{1.6f,.04f,8},2.4f,{.02f,.95f,.25f}),true)->settings={Effect::Heal,25,.5f};
        block("Crossbeam",{0,3.55f,13},{7,.5f,.66f},slate);
        link(block("Security gate",{0,1.64f,13},{2.38f,3.28f,.38f},{.9f,.27f,.04f}),Action::Door);
        link(block("Amber console",{-2.f,1.6f,12.6f},{.68f,.64f,.24f},amber,1.2f),Action::Button);
        link(pad("White exit",{0,.04f,16.5f},2.7f,white),Action::Finish);
        auto player=std::make_unique<GameObject>("Relay operator");
        player->GetComponent<TransformComponent>()->SetLocalPosition({origin.x-1.6f,origin.y+1.f,origin.z});
        Components::controller.Attach(*player,false);
        Components::health.Attach(*player,false);
        scene.AddGameObject(player.get());
        return player.release();
    }catch(...){
        while(scene.GetObjects().size()>initial)scene.RemoveGameObject(scene.GetObjects().back());
        throw;
    }
}
