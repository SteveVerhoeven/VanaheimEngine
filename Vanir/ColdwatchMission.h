#pragma once
#include "SignalStation.h"
#include "Mesh.h"
#include "NameComponent.h"
#include "InteractionBay.h"
#include "PlaySession.h"
#include <fstream>

inline void BuildSignalStation(Scene& scene){
    using R=Coldwatch::Role;
    using V=District::V;
    using Action=Gameplay::Action;
    using Effect=Gameplay::Effect;
    Coldwatch::Layout([&](const char* name,V p,V size,V tint,R role){
        const bool pad=role==R::Heat || role==R::Checkpoint || role==R::Arc || role==R::Exit;
        const float glow=role==R::Fuse?1.2f:role==R::Panel || pad?.85f:0.f;
        CourseFinish finish{.41f,.68f,.27f}; // exposed steel
        if(role==R::Fuse || role==R::Panel) finish={.23f,.08f,0.f};
        else if(pad) finish={.63f,0.f,0.f};
        else if(p.y<0) finish={.91f,0.f,.46f}; // snow deck
        else if(role==R::Gate || tint.x==Coldwatch::rust.x) finish={.67f,.09f,.64f};
        auto* obj=PlaceCourseBlock(scene,{0,0,0},name,p,size,tint,glow,finish);
        if(pad){
            auto& body=Components::physicsBody.Find(*obj)->settings;
            body.trigger=true;
            body.halfY=.25f;
            body.offsetY=.225f;
        }
        if(role==R::Checkpoint || role==R::Heat || role==R::Arc){
            auto& zone=Components::zone.Attach(*obj,true)->settings;
            zone.effect=role==R::Heat?Effect::Heal:role==R::Arc?Effect::Damage:Effect::Checkpoint;
            zone.amount=20;
            zone.interval=role==R::Heat?.5f:1.f;
        }
        if(role==R::Gate || role==R::Panel || role==R::Exit || role==R::Fuse){
            auto& spec=Components::interaction.Attach(*obj,true)->settings;
            spec.action=role==R::Gate?Action::Door:role==R::Panel?Action::Button:
                role==R::Exit?Action::Finish:Action::Pickup;
            spec.channel=7;
            spec.lift=4.4f;
        }
    });
    District::Batch shell,lamps;
    Coldwatch::Scenery(shell,lamps);
    PlaceCourseMesh(scene,"Station landscape",shell,{0,0,0},0.f,{.78f,.05f,.24f});
    PlaceCourseMesh(scene,"Station lamps",lamps,{0,0,0},1.4f,{.25f,0.f,0.f});
    auto keeper=Assets::Decode("../Game/Assets/Characters/SignalKeeper.gltf");
    if(keeper.parts.size()!=1 || !keeper.parts.front().rig)throw std::runtime_error("Signal Keeper rig missing");
    keeper.parts.front().name="Signal Keeper";
    auto rig=std::make_shared<Skeletal::Rig>(*keeper.parts.front().rig);
    if(rig->bones.size()!=15 || rig->clips.size()!=2)throw std::runtime_error("Unexpected Keeper rig");
    rig->clips.push_back(Coldwatch::KeeperStride());
    Skeletal::Validate(*rig,keeper.parts.front().vertices.size());
    keeper.parts.front().rig=rig;
    auto* worker=Assets::Place(scene,keeper.parts.front(),{1.72f,0,5.25f});
    if(!worker)
        throw std::runtime_error("Could not place Signal Keeper");
    worker->GetComponent<ModelComponent>()->GetMesh()->SetPlayback({1,1.f,0.f,true,0,6.f,.35f,.25f});
    auto player=std::make_unique<GameObject>("Signal engineer");
    player->GetComponent<TransformComponent>()->SetLocalPosition({0,1,0});
    Components::controller.Attach(*player,false);
    Components::health.Attach(*player,false);
    scene.AddGameObject(player.get());
    player.release();
    LightingSettings l;
    l.intensity=1.65f;
    l.direction[0]=-.68f;l.direction[1]=.55f;l.direction[2]=-.42f;
    l.skyFill=.4f;
    l.environment=.93f;
    l.shadowSoftness=1.32f;
    l.shadowBias=.0008f;
    l.color[0]=.72f;l.color[1]=.82f;l.color[2]=1.f;
    l.ambient[0]=.095f;l.ambient[1]=.145f;l.ambient[2]=.235f;
    l.fogDensity=.012f;
    l.fogColor[0]=.23f;l.fogColor[1]=.34f;l.fogColor[2]=.48f;
    l.skyZenith[0]=.025f;l.skyZenith[1]=.055f;l.skyZenith[2]=.14f;
    l.shadowCenter[2]=12;
    l.shadowRadius=32;
    l.lights[0]={{-5,3,8.5f},6,{1,.46f,.14f},48,{0,-1,0},-1};
    l.lights[1]={{5,3,8.5f},6,{1,.46f,.14f},48,{0,-1,0},-1};
    l.lights[2]={{0,4,17},7,{1,.52f,.18f},75,{0,-1,0},-1};
    l.lights[3]={{0,2,25},6,{.08f,.82f,1},36,{0,-1,0},-1};
    // Light spilling from the fault and heater marks the two routes in the snow.
    l.lights[4]={{-5,.65f,5.6f},3.7f,{1,.035f,.008f},6,{0,-1,0},-1};
    l.lights[5]={{5,.65f,7.2f},3.3f,{.025f,1,.28f},5,{0,-1,0},-1};
    scene.SetLighting(l);
    scene.EnableShadows(true);
}

// Second run follows the planner's waypoints with ordinary controller input.
// This is a package test only. No movement or aiming is automated in Play.
inline void TestStationNavigation(const std::string& bytes,GameObject& eye){
    auto session=PlaySession::Start(bytes,eye);
    auto& bodies=session->Bodies();
    const auto& nav=session->navigation;
    const auto& actions=bodies.Actions();
    const auto* motor=bodies.Player();
    if(!motor || !nav.Enabled() || nav.Hazards().empty() ||
       !nav.Surface().Find({0,0},{0,25}).empty())
        throw std::runtime_error("Navigation: invalid deck or closed gate crossed");
    const auto position=[&](){return bodies.Simulation().GetPose(motor->Body()).position;};
    const auto advance=[&](){session->Advance(1.f/60.f);};
    const auto first=nav.Route();
    session->Pause(true);
    advance();
    if(first.empty() || session->Ticks()!=0 || nav.Route().size()!=first.size())
        throw std::runtime_error("Navigation: missing initial path or pause failed");
    session->Pause(false);
    float distance=0;
    for(int leg=0;leg<4;++leg){
        const auto target=actions.Target();
        const auto path=nav.Route();
        if(!target || nav.Target()!=target || path.size()<2 || !nav.AvoidingDamage())
            throw std::runtime_error("Navigation: missing safe objective route "+std::to_string(leg));
        distance+=Navigation::Length(path);
        for(size_t i=1;i<path.size() && !session->Complete();++i){
            if(!nav.Surface().Clear(path[i-1],path[i]))
                throw std::runtime_error("Navigation: route cuts a solid");
            for(int frame=0;!session->Complete();++frame){
                const auto p=position();
                const float dx=path[i].x-p.x,dz=path[i].z-p.z;
                const float remaining=std::hypot(dx,dz);
                if(remaining<.012f)break;
                if(frame>=600)throw std::runtime_error("Navigation: movement stalled on leg "+std::to_string(leg));
                const float c=std::cos(motor->Yaw()),s=std::sin(motor->Yaw());
                const float divisor=(std::max)(remaining,Physics::Movement{}.speed/60.f);
                session->input.side=(dx*c-dz*s)/divisor;
                session->input.forward=(dx*s+dz*c)/divisor;
                advance();
            }
        }
        if(leg==3)break;
        const auto goal=nav.Destination();
        const auto p=position();
        const float dx=goal.x-p.x,dz=goal.z-p.z;
        session->input={};
        session->input.lookX=std::atan2(dx,dz)-motor->Yaw();
        session->input.lookY=std::atan2(p.y+.72f-goal.y,std::hypot(dx,dz))-motor->Pitch();
        session->input.interact=true;
        advance();
        if(actions.Target()==target)
            throw std::runtime_error("Navigation: interaction out of reach on leg "+std::to_string(leg));
    }
    const auto& hp=bodies.Health();
    if(!session->Complete() || hp.Deaths()!=0 || hp.Current()!=hp.Maximum() ||
       actions.Secured()!=2 || !nav.Route().empty())
        throw std::runtime_error("Navigation: evacuation, health or route cleanup failed");
    std::ofstream("smoke-navigation.txt")<<"Station route passed. Closed gate, pause, two fuses, desk, "
        "open gate, evacuation, full health. Planned metres "<<distance<<", ticks "<<session->Ticks()<<std::endl;
}

// Use the actual mission and normal movement commands, including a failed
// unlock before either fuse has been collected. No teleport or test grants.
inline void TestSignalStation(GameObject& eye){
    Scene source;
    BuildSignalStation(source);
    const auto gate=source.GetObjectByName("Track gate")->ObjectId();
    const auto bytes=SceneSerializer{}.Snapshot(source);
    const auto before=GameObject::LiveCount();
    auto play=PlaySession::Start(bytes,eye);
    const auto& a=play->Bodies().Actions();
    const auto& hp=play->Bodies().Health();
    const auto& sound=play->audio;
    if(!sound.Enabled())throw std::runtime_error("Signal station audio sources missing");
    for(int i=0;i<StationSounds::Count;++i){
        const auto& samples=StationSounds::Samples(static_cast<StationSounds::Cue>(i));
        if(samples.empty() || samples.front()!=0 || samples.back()!=0 ||
           *std::max_element(samples.begin(),samples.end())<500)
            throw std::runtime_error("Signal station audio sample failed");
    }
    auto step=[&](int count,float forward=0,float side=0,bool use=false){
        play->input.forward=forward;
        play->input.side=side;
        play->input.interact=use;
        for(int i=0;i<count;++i)play->Advance(1.f/60.f);
    };
    auto* keeper=play->World().GetObjectByName("Signal Keeper");
    auto* model=keeper?keeper->GetComponent<ModelComponent>():nullptr;
    auto* mesh=model?model->GetMesh():nullptr;
    auto* context=Locator::GetGraphicsService()->GetDeviceContext();
    if(!mesh || !mesh->Skin() || mesh->Skin()->rig->bones.size()!=15 ||
       mesh->Skin()->rig->clips.size()!=3 || !mesh->UploadPose(context))
        throw std::runtime_error("Signal Keeper snapshot or pose upload failed");
    using KeeperState=Coldwatch::KeeperBrain::State;
    const auto* agent=play->Keeper();
    if(!agent || agent->Current()!=KeeperState::Watch)
        throw std::runtime_error("Signal Keeper controller missing");
    const auto home=agent->Position();
    const auto& skin=*mesh->Skin();
    const auto first=skin.posed;
    const auto start=skin.time;
    play->Pause(true);
    play->Advance(.1f);
    if(skin.time!=start)throw std::runtime_error("Paused rig advanced");
    play->Step();
    if(agent->Current()!=KeeperState::Greet || skin.time<=start || !skin.controller.entered || skin.controller.Weight()<=0 ||
       skin.controller.Weight()>=1 || !mesh->UploadPose(context))
        throw std::runtime_error("Rig did not single-step into a crossfade");
    const auto west=sound.Gains(StationSounds::Cable);
    const auto east=sound.Gains(StationSounds::Heater);
    if(!sound.Suspended() || !(west.left>west.right && west.right>0 &&
       east.right>east.left && east.left>0))
        throw std::runtime_error("Station listener or suspended audio failed");
    const float frozen=skin.controller.Weight();
    play->Advance(.2f);
    if(skin.controller.Weight()!=frozen)throw std::runtime_error("Blend advanced on Pause");
    play->Pause(false);
    play->audio.muted=true;
    step(1);
    if(sound.Suspended() || sound.Gains(StationSounds::Cable).left!=0 ||
       sound.Gains(StationSounds::Wind).left!=0 || sound.Gains(StationSounds::Score).right!=0)
        throw std::runtime_error("Station resume or mute failed");
    play->audio.muted=false;
    step(28);step(30,0,-1);
    if(!mesh->UploadPose(context) || skin.dirty)throw std::runtime_error("Wave upload failed");
    float travel=0;
    for(size_t i=0;i<first.size();++i){
        const auto& p=skin.posed[i].Position;
        const auto& q=first[i].Position;
        travel=(std::max)(travel,std::abs(p.x-q.x)+std::abs(p.y-q.y)+std::abs(p.z-q.z));
    }
    const auto markers=std::count_if(play->events.begin(),play->events.end(),[](const std::string& line){
        return line.find("Signal Keeper / Signal wave / marker")!=std::string::npos;
    });
    if(travel<.15f || markers!=1 || skin.controller.Weight()!=1)
        throw std::runtime_error("Signal Keeper wave or marker failed");
    std::ofstream("smoke-skeleton.txt")<<"Signal Keeper passed. Snapshot, pause, single step, 15 joints, "
        <<first.size()<<" vertices, three DX11 uploads, max L1 travel "<<travel<<std::endl;
    // Still within six metres, but the insulated divider blocks the ray.
    step(128,1);
    const auto playerPos=play->Bodies().Simulation().GetPose(play->Bodies().Player()->Body()).position;
    if(Navigation::Distance(home,{playerPos.x,playerPos.z})>=6.f ||
       agent->Current()!=KeeperState::Watch || skin.controller.active)
        throw std::runtime_error("Signal Keeper sees through divider");
    step(118,1);step(1,0,0,true);
    if(skin.controller.active || skin.controller.Weight()!=0 || !mesh->UploadPose(context))
        throw std::runtime_error("Signal Keeper did not return to watch");
    if(a.Active(gate) || a.Feedback().find("Locked")==std::string::npos)
        throw std::runtime_error("Signal desk lock failed");
    bool patrolled=false,returned=false;
    for(int tick=0;tick<800 && !returned;++tick){
        const auto old=agent->Position();
        step(1);
        const auto current=agent->Position();
        if(!play->navigation.SafeSurface().Clear(old,current))
            throw std::runtime_error("Signal Keeper left safe mesh");
        if(!patrolled && agent->Current()==KeeperState::Patrol && agent->Walking()){
            if(skin.playback.clip!=2 || !mesh->UploadPose(context))
                throw std::runtime_error("Signal Keeper stride upload failed");
            play->Pause(true);
            play->Advance(.1f);
            if(Navigation::Distance(current,agent->Position())!=0)
                throw std::runtime_error("Paused Keeper moved");
            play->Pause(false);
            patrolled=true;
        }
        returned=agent->Current()==KeeperState::Return && agent->Walking();
    }
    if(!patrolled || !returned || Navigation::Distance(home,agent->Position())<2.f)
        throw std::runtime_error("Signal Keeper failed patrol and return");
    play->input.reset=true;
    step(30);
    if(!skin.controller.active || skin.controller.Weight()!=1 || agent->Current()!=KeeperState::Greet ||
       Navigation::Distance(home,agent->Position())!=0)
        throw std::runtime_error("Signal Keeper did not react after reset");
    std::ofstream("smoke-keeper.txt")<<"Keeper passed. Sight, occlusion, patrol, safe path, stride upload, pause, return, reset and greeting."<<std::endl;
    std::ofstream("smoke-controller.txt")<<"Controller passed. Watch, proximity, paused blend, marker, return and re-entry."<<std::endl;
    step(57,1);step(75,0,-1);step(51,1);step(1,0,0,true);
    if(!hp.Checkpoint() || hp.Current()!=80 || a.Secured()!=1)
        throw std::runtime_error("West substation failed");
    step(51,-1);step(150,0,1);step(51,1);step(1,0,0,true);
    if(a.Secured()!=2 || hp.Current()!=80)throw std::runtime_error("East substation failed");
    step(51,-1);step(105,0,-1);step(189,1);step(1,0,0,true);
    if(!a.Active(gate))throw std::runtime_error("Signal desk failed to open gate");
    step(30,0,1);step(135,1);
    if(!play->Complete() || hp.Deaths()!=0)throw std::runtime_error("Station extraction failed");
    if(!sound.Suspended() || sound.Triggers(StationSounds::WestFuse)!=1 ||
       sound.Triggers(StationSounds::EastFuse)!=1 || sound.Triggers(StationSounds::Gate)!=1 ||
       sound.Gains(StationSounds::Cable).left!=0 || sound.Gains(StationSounds::Heater).right!=0)
        throw std::runtime_error("Station audio events or distance cutoff failed");
    std::ofstream("smoke-audio.txt")<<"Offline PCM and mix passed. Cable L, heater R, mute, pause, "
        "resume, two pickup cues, gate, distance cutoff, completion. No hardware playback tested.\n";
    play.reset();
    TestStationNavigation(bytes,eye);
    if(GameObject::LiveCount()!=before || SceneSerializer{}.Snapshot(source)!=bytes)
        throw std::runtime_error("Station source changed");
    std::ofstream("smoke-station.txt")<<"Station passed. Locked desk, reset, checkpoint, arc, heater, both fuses, gate, extraction and Stop.\n";
}
