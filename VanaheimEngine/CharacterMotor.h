#pragma once
#include "PhysicsWorld.h"
#include <algorithm>
#include <cmath>

namespace Physics {
struct Movement {
    float speed=4.f, sprintFactor=1.6f, jumpSpeed=5.f;
};
struct Command {
    float forward=0,side=0,turn=0;
    bool sprint=false,jump=false,reset=false;
    float lookX=0,lookY=0;
    bool interact=false;
};

// One input sample per fixed step. The solver owns vertical velocity and contacts.
class CharacterMotor {
    Id id;
    Pose spawn;
    std::optional<Pose> checkpoint;
    float checkpointYaw=0;
    Movement movement;
    float initialYaw,yaw,pitch=0;
    bool grounded=false;
public:
    CharacterMotor(Id body,Pose start,float heading,Movement config):
        id(body),spawn(start),movement(config),initialYaw(heading),yaw(heading){}
    static Settings Capsule(){
        Settings s;
        s.shape=Shape::Capsule;
        s.movable=true;
        s.upright=true;
        s.radius=.35f;
        s.height=1.1f;
        s.mass=75.f;
        s.friction=0;
        return s;
    }
    Id Body() const {return id;}
    float Yaw() const {return yaw;}
    float Pitch() const {return pitch;}
    bool Grounded() const {return grounded;}
    void ClearSupport(){grounded=false;}
    void SaveCheckpoint(const World& world){
        checkpoint=world.GetPose(id);
        checkpointYaw=yaw;
    }
    void Respawn(World& world){
        world.Teleport(id,checkpoint?*checkpoint:spawn);
        yaw=checkpoint?checkpointYaw:initialYaw;
        pitch=0;
        grounded=false;
    }
    // Return true for a manual reset or fall recovery.
    bool Drive(World& world,const Command& cmd){
        if(cmd.reset)checkpoint.reset();
        const auto& start=checkpoint?*checkpoint:spawn;
        if(cmd.reset || world.GetPose(id).position.y<start.position.y-20.f){
            Respawn(world);
            return true;
        }
        yaw=std::remainder(yaw+cmd.turn*1.6f*static_cast<float>(World::Interval)+cmd.lookX,6.28318531f);
        pitch=std::clamp(pitch+cmd.lookY,-1.45f,1.45f);
        const float speed=movement.speed*(cmd.sprint?movement.sprintFactor:1.f)/
            (std::max)(1.f,std::hypot(cmd.forward,cmd.side));
        const float c=std::cos(yaw),s=std::sin(yaw);
        const float vy=grounded && cmd.jump?movement.jumpSpeed:world.Velocity(id).y;
        world.SetVelocity(id,{(cmd.forward*s+cmd.side*c)*speed,vy,(cmd.forward*c-cmd.side*s)*speed});
        return false;
    }
    void AfterStep(const World& world){
        grounded=false;
        if(world.Velocity(id).y>.1f)return;
        for(const auto& e:world.Events()){
            if(e.trigger || e.phase==Phase::End)continue;
            // Normal points from A towards B. Walls and ceilings cannot support jumps.
            if((e.a==id && e.normalY<=-.7f) || (e.b==id && e.normalY>=.7f)){
                grounded=true;
                return;
            }
        }
    }
};
}
