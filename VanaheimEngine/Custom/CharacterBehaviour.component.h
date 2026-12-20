#pragma once
// The file stem identifies this C++ namespace. The serialized key survives
// file, namespace and display-name changes.
namespace Custom::CharacterBehaviour {
class Behaviour final : public Component {
public:
    bool enabled=true;
    float speed=1.5f;
    void Initialize(Scene*) override {}
    void PostInitialize(Scene*) override {}
    void Update(float) override {}
    void FixedUpdate(float) override {}
    void RuntimeUpdate(float seconds) override {
        if(!enabled || !m_pParentObject || !std::isfinite(seconds) || seconds<=0)return;
        if(auto* t=m_pParentObject->GetComponent<TransformComponent>()){
            auto p=t->GetPosition();
            t->Translate(p.x,p.y,p.z+speed*seconds);
        }
    }
};

inline constexpr Components::Schema<Behaviour,2> schema={"custom.character","Character Behaviour",1,{
    {"enabled",{"Enabled",0,1,1,1},true,
        [](const Behaviour& b){return float(b.enabled);},
        [](Behaviour& b,float n){b.enabled=n!=0;}},
    {"speed",{"Forward speed",-20,20,.1f,1.5f},false,
        [](const Behaviour& b){return b.speed;},
        [](Behaviour& b,float n){b.speed=n;}}
}};
}
