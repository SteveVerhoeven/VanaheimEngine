#pragma once
#include "Component.h"
#include "CharacterMotor.h"

class PlayerControllerComponent final : public Component {
public:
    bool enabled=true;
    bool thirdPerson=false;
    Physics::Movement movement;
    void Initialize(Scene*) override {}
    void PostInitialize(Scene*) override {}
    void FixedUpdate(float) override {}
    void Update(float) override {}
};
