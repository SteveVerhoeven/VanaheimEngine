#pragma once
#include "GameObject.h"
#include "TransformComponent.h"
#include <cmath>

// Authored in degrees per second. Only the runtime advances this behaviour.
class SpinComponent final : public Component {
public:
    bool enabled=true;
    float degreesPerSecond=45.f;

    void Initialize(Scene*) override {}
    void PostInitialize(Scene*) override {}
    void FixedUpdate(float) override {}
    void Update(float) override {}
    void RuntimeUpdate(float seconds) override {
        if(!enabled || !m_pParentObject || !std::isfinite(seconds) || seconds<=0)return;
        auto* transform=m_pParentObject->GetComponent<TransformComponent>();
        if(!transform)return;
        auto angles=transform->GetLocalRotationRadians();
        angles.y=std::remainder(angles.y+DirectX::XMConvertToRadians(degreesPerSecond)*seconds,DirectX::XM_2PI);
        transform->SetLocalRotation(angles);
    }
};
