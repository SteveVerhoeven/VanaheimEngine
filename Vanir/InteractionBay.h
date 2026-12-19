#pragma once
#include "Runtime/CourseGeometry.h"

// The editor and the packaged smoke test use the same generated, editable scene.
inline GameObject* AddInteractionBay(Scene& scene,DirectX::XMFLOAT3 origin){
    using V=District::V;
    using Action=Gameplay::Action;
    const V steel{.095f,.16f,.21f},trim{.29f,.42f,.48f},dark{.02f,.04f,.06f};
    const V orange{.98f,.30f,.045f},teal{.05f,.90f,.65f},gold{1.f,.68f,.08f};
    const auto initial=scene.GetObjects().size();
    auto place=[&](const char* name,V p,V size,V color,float glow=0.f){
        return PlaceCourseBlock(scene,origin,name,p,size,color,glow);
    };
    auto bind=[](GameObject* obj,Action kind){
        auto& spec=Components::interaction.Attach(*obj,true)->settings;
        spec.action=kind;
        spec.channel=kind==Action::Pickup?0:1;
    };
    try{
        place("Bay deck",{1.7f,-.2f,2},{7,.4f,10},trim);
        place("West panel",{-.65f,1.5f,2.7f},{2.3f,3,.4f},steel);
        place("East panel",{4.05f,1.5f,2.7f},{2.3f,3,.4f},steel);
        place("Lintel",{1.7f,3.2f,2.7f},{7,.4f,.55f},dark);
        bind(place("Lift gate",{1.7f,1.48f,2.7f},{2.36f,2.96f,.32f},orange),Action::Door);
        bind(place("Gate button",{0,1.6f,2.4f},{.48f,.48f,.18f},teal,1.2f),Action::Button);
        bind(place("Gate switch",{3.4f,1.6f,2.4f},{.28f,.64f,.18f},gold,1.1f),Action::Switch);
        place("Supply stand",{1.7f,.63f,4.7f},{.8f,1.26f,.8f},steel);
        bind(place("Power cell",{1.7f,1.56f,4.7f},{.36f,.60f,.36f},teal,1.4f),Action::Pickup);
        auto player=std::make_unique<GameObject>("Bay player");
        player->GetComponent<TransformComponent>()->SetLocalPosition({origin.x,origin.y+1.f,origin.z});
        Components::controller.Attach(*player,false);
        scene.AddGameObject(player.get());
        return player.release();
    }catch(...){
        while(scene.GetObjects().size()>initial)scene.RemoveGameObject(scene.GetObjects().back());
        throw;
    }
}
