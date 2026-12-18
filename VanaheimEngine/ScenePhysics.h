#pragma once
#include "CharacterMotor.h"
class Scene;
class GameObject;

// One binding per Play copy. No solver state is stored in the edit document.
class ScenePhysics final {
    struct Link {
        GameObject* object;
        std::weak_ptr<int> lifetime;
        Physics::Id id;
        bool movable;
    };
    std::vector<Link> links;
    Physics::World simulation;
    std::optional<Physics::CharacterMotor> player;
public:
    explicit ScenePhysics(Scene& scene);
    void Step(const Physics::Command& command={});
    const Physics::CharacterMotor* Player() const {return player?&*player:nullptr;}
    void SyncEdits(GameObject* moved=nullptr);
    Physics::World& Simulation(){return simulation;}
    std::size_t Count() const {return links.size();}
};
