#pragma once
#include "InteractionBay.h"

inline GameObject* AddRecoveryCourse(Scene& scene,DirectX::XMFLOAT3 origin){
    using V=District::V;
    using Effect=Gameplay::Effect;
    const auto initial=scene.GetObjects().size();
    auto pad=[&](const char* name,float z,V color,Gameplay::Zone spec){
        auto* obj=PlaceCourseBlock(scene,origin,name,{0,.04f,z},{4.6f,.08f,1.4f},color,.85f);
        auto& body=Components::physicsBody.Find(*obj)->settings;
        body.trigger=true;
        body.halfY=.25f;
        body.offsetY=.21f;
        Components::zone.Attach(*obj,true)->settings=spec;
    };
    try{
        PlaceCourseBlock(scene,origin,"Course deck",{0,-.2f,5},{5,.4f,15},{.21f,.31f,.36f});
        for(float side:{-1.f,1.f})
            PlaceCourseBlock(scene,origin,side<0?"Left barrier":"Right barrier",
                {2.45f*side,.36f,5},{.1f,.72f,15},{.13f,.19f,.25f});
        pad("Checkpoint",2,{.02f,.56f,1.f},{Effect::Checkpoint});
        pad("Heat strip",5,{1.f,.32f,.03f},{Effect::Damage,25,1.f});
        pad("Recovery strip",8,{.08f,.96f,.32f},{Effect::Heal,25,.5f});
        pad("Critical strip",11,{1.f,.025f,.045f},{Effect::Damage,100,0});
        auto player=std::make_unique<GameObject>("Course player");
        player->GetComponent<TransformComponent>()->SetLocalPosition({origin.x,origin.y+1.f,origin.z});
        Components::controller.Attach(*player,false);
        Components::health.Attach(*player,false);
        scene.AddGameObject(player.get());
        return player.release();
    }catch(...){
        while(scene.GetObjects().size()>initial)scene.RemoveGameObject(scene.GetObjects().back());
        throw;
    }
}
