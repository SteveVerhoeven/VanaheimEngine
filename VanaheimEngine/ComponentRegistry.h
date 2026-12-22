#pragma once
#include "GameObject.h"
#include "LightComponent.h"
#include "CameraComponent.h"
#include "TransformComponent.h"
#include "SpinComponent.h"
#include "PhysicsBodyComponent.h"
#include "PlayerControllerComponent.h"
#include "InteractionComponent.h"
#include "HealthComponents.h"
#include <memory>
#include <tuple>
#include <limits>
#include <type_traits>
#include <cmath>
#include <string_view>
#include <stdexcept>

namespace Components {
enum class Kind { Camera, Point, Spot, Sun };
struct Descriptor { Kind kind; const char* name; const char* key; const char* category; };
inline constexpr Descriptor registry[]={
    {Kind::Camera,"Camera","camera","Rendering"},
    {Kind::Point,"Point light","light.point","Lighting"},
    {Kind::Spot,"Spot light","light.spot","Lighting"},
    {Kind::Sun,"Directional light","light.sun","Lighting"}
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

    const char* choices=nullptr;
    bool integer=false;

    bool Valid(float n) const {
        return std::isfinite(n) && n>=range.minimum && n<=range.maximum &&
            (!(integer || choices) || std::trunc(n)==n) && (!toggle || n==0.f || n==1.f);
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
    const char* category="Custom";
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
},"Animation"};

using Body=PhysicsBodyComponent;
using BodySettings=Physics::Settings;
template<auto Member>
constexpr Property<Body> BodyField(const char* key,Scalar range,
    bool (*visible)(const Body&)=nullptr,const char* choices=nullptr){
    using Value=std::decay_t<decltype(BodySettings{}.*Member)>;
    return {key,range,std::is_same_v<Value,bool>,
        [](const Body& b){return static_cast<float>(b.settings.*Member);},
        [](Body& b,float n){
            if constexpr(std::is_same_v<Value,bool>) b.settings.*Member=n!=0.f;
            else if constexpr(std::is_enum_v<Value>) b.settings.*Member=static_cast<Value>(static_cast<int>(n));
            else b.settings.*Member=static_cast<Value>(n);
        },visible,nullptr,choices,std::is_integral_v<Value>};
}
inline bool BoxBody(const Body& b){return b.settings.shape==Physics::Shape::Box;}
inline bool MovingBody(const Body& b){return b.settings.movable;}
inline constexpr Schema<Body,18> physicsBody={"physics","Physics body",1,{
    BodyField<&BodySettings::enabled>("enabled",{"Enabled",0,1,1,1}),
    BodyField<&BodySettings::movable>("dynamic",{"Dynamic",0,1,1,0}),
    BodyField<&BodySettings::gravity>("gravity",{"Gravity",0,1,1,1},MovingBody),
    BodyField<&BodySettings::mass>("mass",{"Mass (kg)",.001f,100000,.1f,1},MovingBody),
    BodyField<&BodySettings::trigger>("trigger",{"Trigger",0,1,1,0}),
    BodyField<&BodySettings::shape>("shape",{"Shape",0,2,1,0},nullptr,"Box\0Sphere\0Capsule\0"),
    BodyField<&BodySettings::halfX>("halfX",{"Half width",.001f,100000,.05f,.5f},BoxBody),
    BodyField<&BodySettings::halfY>("halfY",{"Half height",.001f,100000,.05f,.5f},BoxBody),
    BodyField<&BodySettings::halfZ>("halfZ",{"Half depth",.001f,100000,.05f,.5f},BoxBody),
    BodyField<&BodySettings::radius>("radius",{"Radius",.001f,100000,.05f,.5f},
        [](const Body& b){return !BoxBody(b);}),
    BodyField<&BodySettings::height>("height",{"Cylinder height",.001f,100000,.05f,1},
        [](const Body& b){return b.settings.shape==Physics::Shape::Capsule;}),
    BodyField<&BodySettings::offsetX>("offsetX",{"Center X",-100000,100000,.05f,0}),
    BodyField<&BodySettings::offsetY>("offsetY",{"Center Y",-100000,100000,.05f,0}),
    BodyField<&BodySettings::offsetZ>("offsetZ",{"Center Z",-100000,100000,.05f,0}),
    BodyField<&BodySettings::friction>("friction",{"Friction",0,10,.01f,.5f}),
    BodyField<&BodySettings::bounce>("bounce",{"Bounciness",0,1,.01f,0}),
    BodyField<&BodySettings::category>("category",{"Category bits",1,65535,1,1}),
    BodyField<&BodySettings::mask>("mask",{"Collide mask",0,65535,1,65535})
},"Physics"};

using Player=PlayerControllerComponent;
inline constexpr Schema<Player,5> controller={"player","Player controller",1,{
    {"enabled",{"Enabled",0,1,1,1},true,
        [](const Player& p){return float(p.enabled);},
        [](Player& p,float n){p.enabled=n!=0;}},
    {"speed",{"Walk speed",.5f,10,.1f,4},false,
        [](const Player& p){return p.movement.speed;},
        [](Player& p,float n){p.movement.speed=n;}},
    {"sprint",{"Sprint multiplier",1,2.5f,.05f,1.6f},false,
        [](const Player& p){return p.movement.sprintFactor;},
        [](Player& p,float n){p.movement.sprintFactor=n;}},
    {"jump",{"Jump speed",0,10,.1f,5},false,
        [](const Player& p){return p.movement.jumpSpeed;},
        [](Player& p,float n){p.movement.jumpSpeed=n;}},
    {"thirdPerson",{"Third-person camera",0,1,1,0},true,
        [](const Player& p){return float(p.thirdPerson);},
        [](Player& p,float n){p.thirdPerson=n!=0;}}
},"Gameplay"};

using Interactive=InteractionComponent;
inline constexpr Schema<Interactive,5> interaction={"interaction","Interaction",1,{
    {"enabled",{"Enabled",0,1,1,1},true,
        [](const Interactive& c){return float(c.settings.enabled);},
        [](Interactive& c,float n){c.settings.enabled=n!=0;}},
    {"action",{"Action",0,5,1,0},false,
        [](const Interactive& c){return static_cast<float>(c.settings.action);},
        [](Interactive& c,float n){c.settings.action=static_cast<Gameplay::Action>(static_cast<int>(n));},
        nullptr,nullptr,"Door\0Button\0Switch\0Pickup\0Pressure plate\0Finish zone\0"},
    {"reach",{"Reach (m)",.25f,10,.05f,3},false,
        [](const Interactive& c){return c.settings.reach;},
        [](Interactive& c,float n){c.settings.reach=n;},
        [](const Interactive& c){return !Gameplay::UsesTrigger(c.settings.action);}},
    {"channel",{"Channel",0,65535,1,0},false,
        [](const Interactive& c){return float(c.settings.channel);},
        [](Interactive& c,float n){c.settings.channel=static_cast<int>(n);},
        nullptr,nullptr,nullptr,true},
    {"lift",{"Door lift (m)",.1f,20,.1f,3},false,
        [](const Interactive& c){return c.settings.lift;},
        [](Interactive& c,float n){c.settings.lift=n;},
        [](const Interactive& c){return c.settings.action==Gameplay::Action::Door;}}
},"Gameplay"};

using Health=PlayerHealthComponent;
inline constexpr Schema<Health,2> health={"playerHealth","Player health",1,{
    {"enabled",{"Enabled",0,1,1,1},true,
        [](const Health& h){return float(h.enabled);},
        [](Health& h,float v){h.enabled=v!=0;}},
    {"maximum",{"Max health",1,10000,1,100},false,
        [](const Health& h){return float(h.maximum);},
        [](Health& h,float v){h.maximum=static_cast<int>(v);},nullptr,nullptr,nullptr,true}
},"Gameplay"};

using Area=EffectZoneComponent;
inline bool HasAmount(const Area& a){return a.settings.effect!=Gameplay::Effect::Checkpoint;}
inline constexpr Schema<Area,4> zone={"effectZone","Effect zone",1,{
    {"enabled",{"Enabled",0,1,1,1},true,
        [](const Area& a){return float(a.settings.enabled);},
        [](Area& a,float v){a.settings.enabled=v!=0;}},
    {"effect",{"Effect",0,2,1,0},false,
        [](const Area& a){return static_cast<float>(a.settings.effect);},
        [](Area& a,float v){a.settings.effect=static_cast<Gameplay::Effect>(static_cast<int>(v));},
        nullptr,nullptr,"Damage\0Heal\0Checkpoint\0"},
    {"amount",{"Amount",1,10000,1,25},false,
        [](const Area& a){return float(a.settings.amount);},
        [](Area& a,float v){a.settings.amount=static_cast<int>(v);},HasAmount,nullptr,nullptr,true},
    {"interval",{"Repeat (s)",0,120,.05f,1},false,
        [](const Area& a){return a.settings.interval;},
        [](Area& a,float v){a.settings.interval=v;},HasAmount}
},"Gameplay"};

} // namespace Components
#include "../.deps/ComponentList.inl"

namespace Components {
constexpr bool StableKey(const char* key){
    if(!key || !*key)return false;
    for(;*key;++key){
        const char c=*key;
        if(!(c>='a' && c<='z') && !(c>='A' && c<='Z') && !(c>='0' && c<='9') &&
            c!='.' && c!='_' && c!='-')return false;
    }
    return true;
}

template<class T,size_t N>
constexpr bool ValidSchema(const Schema<T,N>& s){
    static_assert(std::is_convertible_v<T*,Component*> && std::is_default_constructible_v<T>,
                  "Components must be public, concrete and default constructible");
    if(!StableKey(s.key) || !s.name || !*s.name || !s.category || !*s.category || s.version<1)return false;
    for(const auto& item:registry)if(std::string_view(item.key)==s.key)return false;
    constexpr float limit=(std::numeric_limits<float>::max)();
    for(size_t i=0;i<N;++i){
        const auto& p=s.fields[i];
        const auto& r=p.range;
        if(!StableKey(p.key) || std::string_view(p.key)=="version" || !p.get || !p.set ||
           !r.name || !*r.name || !(r.minimum>=-limit && r.minimum<=r.initial &&
           r.initial<=r.maximum && r.maximum<=limit && r.step>0 && r.step<=limit))return false;
        if(p.toggle && (r.minimum!=0 || r.maximum!=1 || (r.initial!=0 && r.initial!=1)))return false;
        for(size_t j=0;j<i;++j)if(std::string_view(s.fields[j].key)==p.key)return false;
    }
    return true;
}

template<size_t I=0,size_t J=0> constexpr bool CheckSchemas(){
    if constexpr(I==std::tuple_size_v<decltype(schemas)>)return true;
    else if constexpr(J<I){
        constexpr auto& a=std::get<I>(schemas);
        constexpr auto& b=std::get<J>(schemas);
        static_assert(!std::is_same_v<typename std::decay_t<decltype(a)>::Type,
                                      typename std::decay_t<decltype(b)>::Type>,"Duplicate component type");
        static_assert(std::string_view(a.key)!=b.key,"Duplicate component key");
        return CheckSchemas<I,J+1>();
    }else{
        static_assert(ValidSchema(std::get<I>(schemas)),"Invalid component metadata");
        return CheckSchemas<I+1>();
    }
}
static_assert(CheckSchemas());

template<class Visitor> void Visit(Visitor&& visit){
    std::apply([&](const auto&... schema){(visit(schema),...);},schemas);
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
