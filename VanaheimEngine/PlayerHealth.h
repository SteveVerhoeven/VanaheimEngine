#pragma once
#include "CharacterMotor.h"
#include <map>
#include <string>

namespace Gameplay {
enum class Effect { Damage, Heal, Checkpoint };
struct Zone {
    Effect effect=Effect::Damage;
    int amount=25;
    float interval=1.f; // Seconds between pulses. Zero applies once per entry.
    bool enabled=true;
};

// Only the Play copy owns hit points, timers and the active checkpoint.
class PlayerHealth {
    using Id=Physics::Id;
    struct Source {
        Zone zone;
        unsigned long long due=0;
        bool entered=false;
    };
    std::map<Id,Source> sources;
    int limit=0,hp=0;
    unsigned long long tick=0;
    Id checkpoint=0;
    unsigned deaths=0;
    std::string feedback;
    bool respawned=false;
public:
    void Enable(int maximum){limit=hp=maximum;}
    void Add(Id id,Zone zone){
        if(zone.enabled)sources.emplace(id,Source{zone});
    }
    bool Enabled() const {return limit>0;}
    bool HasZones() const {return !sources.empty();}
    int Current() const {return hp;}
    int Maximum() const {return limit;}
    unsigned Deaths() const {return deaths;}
    Id Checkpoint() const {return checkpoint;}
    const std::string& Feedback() const {return feedback;}
    bool Respawned() const {return respawned;}

    void Tick(Physics::World& world,Physics::CharacterMotor& player,bool recovered,bool manual){
        feedback.clear();
        respawned=false;
        if(!Enabled())return;
        ++tick;
        if(recovered){
            hp=limit;
            if(manual)checkpoint=0;
            feedback=manual?"Reset to start":"Fall recovery";
        }
        // Resolve simultaneous triggers independently of solver callback order.
        int damage=0,healing=0;
        Id candidate=0;
        bool unsafe=false;
        for(const auto& e:world.Events()){
            if(!e.trigger)continue;
            const auto body=player.Body();
            const auto id=e.a==body?e.b:e.b==body?e.a:0;
            auto it=sources.find(id);
            if(it==sources.end())continue;
            auto& src=it->second;
            if(e.phase==Physics::Phase::End){src.entered=false;continue;}
            const auto& zone=src.zone;
            if(zone.effect==Effect::Checkpoint){
                if(!candidate || id<candidate)candidate=id;
                continue;
            }
            if(zone.effect==Effect::Damage)unsafe=true;
            if(e.phase!=Physics::Phase::Begin && src.entered &&
                (zone.interval==0.f || tick<src.due))continue;
            src.entered=true;
            src.due=tick+static_cast<unsigned>(std::lround(zone.interval/Physics::World::Interval));
            int& total=zone.effect==Effect::Damage?damage:healing;
            total=(std::min)(limit,total+zone.amount);
        }
        if(candidate && candidate!=checkpoint && !unsafe && player.Grounded()){
            player.SaveCheckpoint(world);
            checkpoint=candidate;
            feedback="Checkpoint saved";
        }
        if(damage>=hp){
            ++deaths;
            hp=limit;
            player.Respawn(world);
            respawned=true;
            feedback=checkpoint?"Respawned at checkpoint":"Respawned at start";
            return;
        }
        const int before=hp;
        hp=(std::min)(limit,hp-damage+healing);
        if(hp<before)feedback="Damage  -"+std::to_string(before-hp);
        if(hp>before)feedback="Health  +"+std::to_string(hp-before);
    }
};
}
