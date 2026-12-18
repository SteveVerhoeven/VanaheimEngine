#pragma once
#include "PhysicsWorld.h"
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
public:
    explicit ScenePhysics(Scene& scene);
    void Step();
    void SyncEdits(GameObject* moved=nullptr);
    Physics::World& Simulation(){return simulation;}
    std::size_t Count() const {return links.size();}
};
