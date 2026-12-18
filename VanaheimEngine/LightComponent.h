#pragma once
#include "Component.h"
#include <DirectXMath.h>

// Serialized values are independent of device handles and the frame's slot assignments.
struct LightProperties {
    enum Type { Point, Spot, Directional };
    int type=Point,enabled=1;
    float power=12.f,radius=9.f,cone=.72f;
    DirectX::XMFLOAT3 color{1.f,.82f,.63f};
};
class LightComponent final : public Component {
public:
    LightProperties data;
    void Initialize(Scene*) override {}
    void PostInitialize(Scene*) override {}
    void Update(float) override {}
    void FixedUpdate(float) override {}
};
