#pragma once
#include "SignalStation.h"
#include "Mesh.h"
#include "NameComponent.h"
#include "CourseGeometry.h"
#include "PlaySession.h"
#include <fstream>

inline void BuildSignalStation(Scene& scene){
    using R=Coldwatch::Role;
    using V=District::V;
    using Action=Gameplay::Action;
    using Effect=Gameplay::Effect;
    Coldwatch::Layout([&](const char* name,V p,V size,V tint,R role){
        const bool pad=role==R::Heat || role==R::Checkpoint || role==R::Arc || role==R::Exit;
        const float glow=role==R::Fuse?1.2f:role==R::Panel || pad?.85f:0.f;
        CourseFinish finish{.41f,.68f,.27f}; // exposed steel
        if(role==R::Fuse || role==R::Panel) finish={.23f,.08f,0.f};
        else if(pad) finish={.63f,0.f,0.f};
        else if(p.y<0) finish={.91f,0.f,.46f}; // snow deck
        else if(role==R::Gate || tint.x==Coldwatch::rust.x) finish={.67f,.09f,.64f};
        auto* obj=PlaceCourseBlock(scene,{0,0,0},name,p,size,tint,glow,finish);
        if(pad){
            auto& body=Components::physicsBody.Find(*obj)->settings;
            body.trigger=true;
            body.halfY=.25f;
            body.offsetY=.225f;
        }
        if(role==R::Checkpoint || role==R::Heat || role==R::Arc){
            auto& zone=Components::zone.Attach(*obj,true)->settings;
            zone.effect=role==R::Heat?Effect::Heal:role==R::Arc?Effect::Damage:Effect::Checkpoint;
            zone.amount=20;
            zone.interval=role==R::Heat?.5f:1.f;
        }
        if(role==R::Gate || role==R::Panel || role==R::Exit || role==R::Fuse){
            auto& spec=Components::interaction.Attach(*obj,true)->settings;
            spec.action=role==R::Gate?Action::Door:role==R::Panel?Action::Button:
                role==R::Exit?Action::Finish:Action::Pickup;
            spec.channel=7;
            spec.lift=4.4f;
        }
    });
    District::Batch shell,lamps;
    Coldwatch::Scenery(shell,lamps);
    PlaceCourseMesh(scene,"Station landscape",shell,{0,0,0},0.f,{.78f,.05f,.24f});
    PlaceCourseMesh(scene,"Station lamps",lamps,{0,0,0},1.4f,{.25f,0.f,0.f});
    auto keeper=Assets::Decode("../Game/Assets/Characters/SignalKeeper.gltf");
    if(keeper.parts.size()!=1 || !keeper.parts.front().rig)throw std::runtime_error("Signal Keeper rig missing");
    keeper.parts.front().name="Signal Keeper";
    auto rig=std::make_shared<Skeletal::Rig>(*keeper.parts.front().rig);
    if(rig->bones.size()!=15 || rig->clips.size()!=2)throw std::runtime_error("Unexpected Keeper rig");
    rig->clips.push_back(Coldwatch::KeeperStride());
    Skeletal::Validate(*rig,keeper.parts.front().vertices.size());
    keeper.parts.front().rig=rig;
    auto* worker=Assets::Place(scene,keeper.parts.front(),{1.72f,0,5.25f});
    if(!worker)
        throw std::runtime_error("Could not place Signal Keeper");
    worker->GetComponent<ModelComponent>()->GetMesh()->SetPlayback({1,1.f,0.f,true,0,6.f,.35f,.25f});
    auto player=std::make_unique<GameObject>("Signal engineer");
    player->GetComponent<TransformComponent>()->SetLocalPosition({0,1,0});
    Components::controller.Attach(*player,false);
    Components::health.Attach(*player,false);
    scene.AddGameObject(player.get());
    player.release();
    LightingSettings l;
    l.intensity=1.65f;
    l.direction[0]=-.68f;l.direction[1]=.55f;l.direction[2]=-.42f;
    l.skyFill=.4f;
    l.environment=.93f;
    l.shadowSoftness=1.32f;
    l.shadowBias=.0008f;
    l.color[0]=.72f;l.color[1]=.82f;l.color[2]=1.f;
    l.ambient[0]=.095f;l.ambient[1]=.145f;l.ambient[2]=.235f;
    l.fogDensity=.012f;
    l.fogColor[0]=.23f;l.fogColor[1]=.34f;l.fogColor[2]=.48f;
    l.skyZenith[0]=.025f;l.skyZenith[1]=.055f;l.skyZenith[2]=.14f;
    l.shadowCenter[2]=12;
    l.shadowRadius=32;
    l.lights[0]={{-5,3,8.5f},6,{1,.46f,.14f},48,{0,-1,0},-1};
    l.lights[1]={{5,3,8.5f},6,{1,.46f,.14f},48,{0,-1,0},-1};
    l.lights[2]={{0,4,17},7,{1,.52f,.18f},75,{0,-1,0},-1};
    l.lights[3]={{0,2,25},6,{.08f,.82f,1},36,{0,-1,0},-1};
    // Light spilling from the fault and heater marks the two routes in the snow.
    l.lights[4]={{-5,.65f,5.6f},3.7f,{1,.035f,.008f},6,{0,-1,0},-1};
    l.lights[5]={{5,.65f,7.2f},3.3f,{.025f,1,.28f},5,{0,-1,0},-1};
    scene.SetLighting(l);
    scene.EnableShadows(true);
}

inline Scene& CreateSignalStation(){
    auto* scenes=Locator::GetSceneManagerService();
    auto* scene=scenes->CreateNewGameScene();
    scene->ActivateScene();
    scenes->Initialize();
    scenes->PostInitialize();
    auto* eye=scene->GetSceneCamera();
    eye->GetComponent<CameraComponent>()->SetFOV(DirectX::XMConvertToRadians(65.f));
    eye->GetComponent<TransformComponent>()->Translate(0,5,-4);
    eye->GetComponent<TransformComponent>()->Rotate(14,0,0);
    BuildSignalStation(*scene);
    return *scene;
}
