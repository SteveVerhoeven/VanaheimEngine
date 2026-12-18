#pragma once
#include "CharacterMotor.h"
#include "Interactions.h"
#include "PlayerHealth.h"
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
    Gameplay::Interactions interactions;
    Gameplay::PlayerHealth health;
    std::optional<Physics::CharacterMotor> player;
public:
    explicit ScenePhysics(Scene& scene);
    static bool Describe(GameObject& obj,Physics::Settings& settings,Physics::Pose& pose);
    void Step(const Physics::Command& command={});
    const Physics::CharacterMotor* Player() const {return player?&*player:nullptr;}
    void Interact(Scene& scene,GameObject& camera,bool use);
    const Gameplay::Interactions& Actions() const {return interactions;}
    const Gameplay::PlayerHealth& Health() const {return health;}
    void SyncEdits(GameObject* moved=nullptr);
    Physics::World& Simulation(){return simulation;}
    bool MissingStaticSupport() const;
    std::size_t Count() const {return links.size();}
};
