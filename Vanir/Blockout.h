#pragma once
#include "PrimitiveGeometry.h"
namespace Blockout {
    inline bool open=false;
    inline bool collider=false;
    GameObject* Place(Scene& scene,Shape shape,DirectX::XMFLOAT3 center,bool solid);
    void Create(Shape shape,float u=-1.f,float v=-1.f);
    void Palette();
    void Smoke(int frame,Scene& scene,InspectorUI& panel);
}
