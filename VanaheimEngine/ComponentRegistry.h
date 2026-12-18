#pragma once
#include "GameObject.h"
#include "LightComponent.h"
#include "CameraComponent.h"
#include "TransformComponent.h"
#include "SpinComponent.h"
#include <memory>
#include <type_traits>
#include <cmath>
#include <string_view>
#include <stdexcept>

namespace Components {
enum class Kind { Camera, Point, Spot, Sun };
struct Descriptor { Kind kind; const char* name; };
inline constexpr Descriptor registry[]={
    {Kind::Camera,"Camera"},{Kind::Point,"Point light"},{Kind::Spot,"Spot light"},{Kind::Sun,"Directional light"}
};
inline bool Available(GameObject& obj,Kind kind){
    if(obj.locked || obj.GetToBeRemoved() || !obj.HasComponent<TransformComponent>())return false;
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
inline constexpr Scalar surface[]={{"Opacity",0.f,1.f,.01f,1.f},{"Roughness",.045f,1.f,.01f,.65f},{"Metallic",0.f,1.f,.01f,0.f},{"Emission",0.f,10.f,.05f,0.f},{"Weathering",0.f,1.f,.01f,0.f}};
}

namespace Components {
// Stable keys belong to the file format. Display labels may change independently.
// Bindings use functions rather than byte offsets so native setters stay in charge.
template<class T> struct Property {
    const char* key;
    Scalar range;
    bool toggle;
    float (*get)(const T&);
    void (*set)(T&,float);
    bool (*visible)(const T&)=nullptr;
    bool (*allowed)(const T&,float)=nullptr;

    bool Valid(float n) const {
        return std::isfinite(n) && n>=range.minimum && n<=range.maximum &&
            (!toggle || n==0.f || n==1.f);
    }
    bool Apply(T& target,float n) const {
        if(!Valid(n) || (allowed && !allowed(target,n)))return false;
        set(target,n);
        return true;
    }
    bool Edit(GameObject& obj,float n) const {
        if(obj.locked || obj.GetToBeRemoved())return false;
        auto* target=obj.GetComponent<T>();
        return target && (!visible || visible(*target)) && Apply(*target,n);
    }
};

inline constexpr Property<CameraComponent> lens[]={
    {"Preview",{"Preview enabled",0,1,1,1},true,
        [](const CameraComponent& c){return float(c.previewEnabled);},
        [](CameraComponent& c,float n){c.previewEnabled=n!=0;}},
    {"Near",{"Near",.001f,999999.f,.01f,.1f},false,
        [](const CameraComponent& c){return c.GetNear();},
        [](CameraComponent& c,float n){c.SetNear(n);},nullptr,
        [](const CameraComponent& c,float n){return n<c.GetFar();}},
    {"Far",{"Far",.002f,1000000.f,1,5000},false,
        [](const CameraComponent& c){return c.GetFar();},
        [](CameraComponent& c,float n){c.SetFar(n);},nullptr,
        [](const CameraComponent& c,float n){return n>c.GetNear();}},
    {"FOV",{"FOV",1,179,.5f,45},false,
        [](const CameraComponent& c){return c.GetFOV_Degrees();},
        [](CameraComponent& c,float n){c.SetFOV(DirectX::XMConvertToRadians(n));}}
};

inline constexpr Property<LightComponent> illumination[]={
    {"Enabled",{"Enabled",0,1,1,1},true,
        [](const LightComponent& c){return float(c.data.enabled);},
        [](LightComponent& c,float n){c.data.enabled=int(n);}},
    {"Power",{"Power",0,500,.1f,12},false,
        [](const LightComponent& c){return c.data.power;},
        [](LightComponent& c,float n){c.data.power=n;}},
    {"Radius",{"Radius",.1f,1000,.1f,9},false,
        [](const LightComponent& c){return c.data.radius;},
        [](LightComponent& c,float n){c.data.radius=n;},
        [](const LightComponent& c){return c.data.type!=LightProperties::Directional;}},
    {"Cone",{"Cone cosine",0,.98f,.01f,.72f},false,
        [](const LightComponent& c){return c.data.cone;},
        [](LightComponent& c,float n){c.data.cone=n;},
        [](const LightComponent& c){return c.data.type==LightProperties::Spot;}}
};

template<class T,size_t N> struct Schema {
    using Type=T;
    const char* key;
    const char* name;
    int version;
    Property<T> fields[N];
    T* Find(const GameObject& o) const {return o.GetComponent<T>();}
    bool Available(const GameObject& o) const {
        return !o.locked && !o.GetToBeRemoved() && o.HasComponent<TransformComponent>() && !Find(o);
    }
    // Construction during scene load is followed by the normal scene lifecycle.
    // Components added to live objects receive both hooks immediately.
    T* Attach(GameObject& o,bool live) const {
        if(Find(o) || !o.HasComponent<TransformComponent>())return nullptr;
        auto owned=std::make_unique<T>();
        auto* ptr=owned.get();
        o.AddComponent(ptr);
        owned.release();
        if(live){
            try{
                Component* part=ptr;
                part->Initialize(o.GetParentScene());
                part->PostInitialize(o.GetParentScene());
            }catch(...){o.RemoveComponent<T>();throw;}
        }
        return ptr;
    }
    bool Add(GameObject& o) const {return Available(o) && Attach(o,true);}
    bool Remove(GameObject& o) const {
        if(o.locked || o.GetToBeRemoved() || !Find(o))return false;
        o.RemoveComponent<T>();
        return true;
    }
};

inline constexpr Schema<SpinComponent,2> spin={"spin","Spin",1,{
    {"enabled",{"Enabled",0,1,1,1},true,
        [](const SpinComponent& c){return float(c.enabled);},
        [](SpinComponent& c,float n){c.enabled=n!=0;}},
    {"speed",{"Degrees / second",-720,720,.5f,45},false,
        [](const SpinComponent& c){return c.degreesPerSecond;},
        [](SpinComponent& c,float n){c.degreesPerSecond=n;}}
}};

// Register a new schema here once. All consumers visit this same list.
template<class Visitor> void Visit(Visitor&& visit){
    visit(spin);
}

struct Snapshot {
    std::string_view type;
    std::vector<float> values;
    bool operator==(const Snapshot& rhs) const {return type==rhs.type && values==rhs.values;}
};
template<class T,size_t N>
Snapshot Capture(const Schema<T,N>& schema,const T& target){
    Snapshot result{schema.key,{}};
    result.values.reserve(N);
    for(const auto& prop:schema.fields)result.values.push_back(prop.get(target));
    return result;
}
template<class T,size_t N>
bool Assign(const Schema<T,N>& schema,T& target,const Snapshot& state){
    if(state.type!=schema.key || state.values.size()!=N)return false;
    for(size_t i=0;i<N;++i){
        const auto& p=schema.fields[i];
        if(!p.Valid(state.values[i]) || (p.allowed && !p.allowed(target,state.values[i])))return false;
    }
    for(size_t i=0;i<N;++i)schema.fields[i].set(target,state.values[i]);
    return true;
}
inline std::vector<Snapshot> CaptureAll(const GameObject& obj){
    std::vector<Snapshot> result;
    Visit([&](const auto& schema){
        if(auto* part=schema.Find(obj))result.push_back(Capture(schema,*part));
    });
    return result;
}
inline void RestoreAll(GameObject& obj,const std::vector<Snapshot>& saved){
    Visit([&](const auto& schema){
        using T=typename std::decay_t<decltype(schema)>::Type;
        auto* part=schema.Find(obj);
        for(const auto& snapshot:saved)if(snapshot.type==schema.key){
            if(!part)part=schema.Attach(obj,true);
            if(!part || !Assign(schema,*part,snapshot))throw std::logic_error("Invalid history snapshot");
            return;
        }
        if(part)obj.RemoveComponent<T>();
    });
}
}
