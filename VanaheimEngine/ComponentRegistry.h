#pragma once
#include "GameObject.h"
#include "LightComponent.h"
#include "CameraComponent.h"
#include "TransformComponent.h"
#include <memory>

namespace Components {
enum class Kind { Camera, Point, Spot, Sun };
struct Descriptor { Kind kind; const char* name; };
inline constexpr Descriptor registry[]={
    {Kind::Camera,"Camera"},{Kind::Point,"Point light"},{Kind::Spot,"Spot light"},{Kind::Sun,"Directional light"}
};
inline bool Available(GameObject& obj,Kind kind){
    if(obj.locked || !obj.HasComponent<TransformComponent>())return false;
    return kind==Kind::Camera?!obj.HasComponent<CameraComponent>():!obj.HasComponent<LightComponent>();
}
inline bool Add(GameObject& obj,Kind kind){
    if(!Available(obj,kind))return false;
    if(kind==Kind::Camera){
        auto camera=std::make_unique<CameraComponent>();
        camera->SetUpdateFlags(VIEW|VIEWPROJECTION|VIEWINVERSE|VIEWPROJECTIONINVERSE|PROJECTION);
        obj.AddComponent(camera.get());camera.release();
    }else{
        auto light=std::make_unique<LightComponent>();
        auto& value=light->data;
        value.type=kind==Kind::Sun?LightProperties::Directional:kind==Kind::Spot?LightProperties::Spot:LightProperties::Point;
        if(kind==Kind::Sun)value.power=2.5f;
        obj.AddComponent(light.get());light.release();
    }
    return true;
}
struct Scalar {
    const char* name;
    float minimum,maximum,step,initial;
};
inline constexpr Scalar lens[]={{"Near",.001f,999999.f,.01f,.1f},{"Far",.002f,1000000.f,1.f,5000.f},{"FOV",1.f,179.f,.5f,45.f}};
inline constexpr Scalar illumination[]={{"Power",0.f,500.f,.1f,12.f},{"Radius",.1f,1000.f,.1f,9.f},{"Cone cosine",0.f,.98f,.01f,.72f}};
inline constexpr Scalar surface[]={{"Opacity",0.f,1.f,.01f,1.f},{"Roughness",.045f,1.f,.01f,.65f},{"Metallic",0.f,1.f,.01f,0.f},{"Emission",0.f,10.f,.05f,0.f},{"Weathering",0.f,1.f,.01f,0.f}};
}
