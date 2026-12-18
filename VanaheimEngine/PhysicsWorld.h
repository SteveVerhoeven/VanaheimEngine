#pragma once
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

// The engine interface deliberately has no dependency on the solver or renderer.
namespace Physics {
using Id = unsigned long long;
struct Vec3 { float x=0, y=0, z=0; };
struct Pose {
    Vec3 position;
    float qx=0, qy=0, qz=0, qw=1;
};
enum class Shape { Box, Sphere, Capsule };
struct Settings {
    Shape shape=Shape::Box;
    bool enabled=true, movable=false, trigger=false, gravity=true, upright=false;
    float halfX=.5f, halfY=.5f, halfZ=.5f, radius=.5f, height=1.f;
    float offsetX=0, offsetY=0, offsetZ=0;
    float mass=1.f, friction=.5f, bounce=0.f;
    std::uint16_t category=1, mask=65535;
};
// Mesh bounds and collider offsets are in object space, before transform scale.
bool FitBox(Settings& settings,Vec3 center,Vec3 extents,bool solidFloor);
enum class Phase { Begin, Stay, End };
struct Event { Id a,b; bool trigger; Phase phase; float normalY=0; };
struct Hit { Id id; Vec3 point,normal; float fraction; };

class World final {
    struct Impl;
    std::unique_ptr<Impl> impl;
public:
    static constexpr double Interval=1.0/60.0;
    World();
    ~World();
    World(const World&)=delete;
    World& operator=(const World&)=delete;
    bool Add(Id id,const Settings& settings,const Pose& pose);
    void Remove(Id id);
    const Settings* GetSettings(Id id) const;
    Pose GetPose(Id id) const;
    Vec3 Velocity(Id id) const;
    bool SetVelocity(Id id,Vec3 velocity);
    bool Teleport(Id id,const Pose& pose);
    bool CanLift(Id id,float deltaY) const;
    void Step();
    // Event values belong to the last completed tick and never hold solver pointers.
    const std::vector<Event>& Events() const;
    std::optional<Hit> Raycast(Vec3 start,Vec3 end,std::uint16_t mask=65535,
                               Id ignore=0,bool includeTriggers=false) const;
};
}
