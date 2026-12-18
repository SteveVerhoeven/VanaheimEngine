#pragma once
#include "Component.h"
#include "Interactions.h"

class InteractionComponent final : public Component {
public:
    Gameplay::Interaction settings;
    void Initialize(Scene*) override {}
    void PostInitialize(Scene*) override {}
    void FixedUpdate(float) override {}
    void Update(float) override {}
};
