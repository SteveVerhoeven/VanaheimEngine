#pragma once
#include "Component.h"
#include "PhysicsWorld.h"

// Serializable authoring data only. ScenePhysics owns all live bodies.
class PhysicsBodyComponent final : public Component {
public:
    Physics::Settings settings;
    void Initialize(Scene*) override {}
    void PostInitialize(Scene*) override {}
    void FixedUpdate(float) override {}
    void Update(float) override {}
};
