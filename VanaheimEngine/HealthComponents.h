#pragma once
#include "Component.h"
#include "PlayerHealth.h"

class PlayerHealthComponent final : public Component {
public:
    bool enabled=true;
    int maximum=100;
    void Initialize(Scene*) override {}
    void PostInitialize(Scene*) override {}
    void FixedUpdate(float) override {}
    void Update(float) override {}
};

class EffectZoneComponent final : public Component {
public:
    Gameplay::Zone settings;
    void Initialize(Scene*) override {}
    void PostInitialize(Scene*) override {}
    void FixedUpdate(float) override {}
    void Update(float) override {}
};
