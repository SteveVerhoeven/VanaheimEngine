#pragma once
#include "ComponentRegistry.h"
#include "Scene.h"

// The Hierarchy command and Windows integration test exercise the same setup.
inline GameObject* AddPhysicsDrop(Scene& scene,DirectX::XMFLOAT3 center){
    auto add=[&](const char* name,float x,float y,const Physics::Settings& settings){
        auto obj=std::make_unique<GameObject>(name);
        obj->GetComponent<TransformComponent>()->SetLocalPosition({center.x+x,center.y+y,center.z});
        Components::physicsBody.Attach(*obj,false)->settings=settings;
        scene.AddGameObject(obj.get());
        return obj.release();
    };
    Physics::Settings floor;
    floor.halfX=3.f;
    floor.halfY=.25f;
    floor.halfZ=2.f;
    add("Drop floor",0,-2.25f,floor);
    Physics::Settings gate=floor;
    gate.halfY=.1f;
    gate.trigger=true;
    gate.category=2;
    add("Drop trigger",0,0,gate);
    Physics::Settings falling;
    falling.movable=true;
    falling.shape=Physics::Shape::Capsule;
    add("Drop capsule",1.3f,2,falling);
    falling.shape=Physics::Shape::Sphere;
    return add("Drop sphere",-1.3f,2,falling);
}

// A small, asset-free lane with a checkpoint, a wall to sidestep and a low hurdle.
inline GameObject* AddMovementCourse(Scene& scene,DirectX::XMFLOAT3 origin){
    auto box=[&](const char* name,Physics::Vec3 p,Physics::Vec3 half,bool trigger=false){
        auto obj=std::make_unique<GameObject>(name);
        obj->GetComponent<TransformComponent>()->SetLocalPosition({origin.x+p.x,origin.y+p.y,origin.z+p.z});
        auto& s=Components::physicsBody.Attach(*obj,false)->settings;
        s.halfX=half.x;
        s.halfY=half.y;
        s.halfZ=half.z;
        s.trigger=trigger;
        scene.AddGameObject(obj.release());
    };
    box("Practice floor",{0,-.5f,5},{5,.5f,8});
    box("Left rail",{-5,.5f,5},{.1f,.5f,8});
    box("Right rail",{5,.5f,5},{.1f,.5f,8});
    box("Checkpoint",{0,1.25f,2},{2,1.25f,.1f},true);
    box("Practice wall",{0,1.5f,5},{2,1.5f,.5f});
    box("Hurdle",{0,.25f,8},{5,.25f,.15f});
    box("Finish",{0,1.25f,11},{4.8f,1.25f,.1f},true);
    auto player=std::make_unique<GameObject>("Player start");
    player->GetComponent<TransformComponent>()->SetLocalPosition({origin.x,origin.y+1.f,origin.z});
    Components::controller.Attach(*player,false);
    scene.AddGameObject(player.get());
    return player.release();
}
