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
