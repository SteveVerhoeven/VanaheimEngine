#pragma once
#include "PhysicsFixture.h"
#include "PlaySession.h"
#include <fstream>

inline void TestPhysicsPlay(GameObject& eye){
    auto require=[](bool pass,const char* why){if(!pass)throw std::runtime_error(why);};
    Scene sample;
    auto* original=AddPhysicsDrop(sample,{0,0,0});
    auto* floor=sample.GetObjectByName("Drop floor");
    auto* body=Components::physicsBody.Find(*original);
    const auto state=Components::Capture(Components::physicsBody,*body);
    for(const auto& prop:Components::physicsBody.fields){
        if(std::string_view(prop.key)=="shape")require(!prop.Apply(*body,1.5f),"Accepted fractional physics shape");
        if(std::string_view(prop.key)=="mask")require(!prop.Apply(*body,-1),"Accepted invalid physics mask");
    }
    const auto before=GameObject::LiveCount();
    require(original->Reparent(floor,false),"Physics parent setup");
    bool failed=false;
    try{PlaySession::Start(SceneSerializer{}.Snapshot(sample),eye);}
    catch(const std::exception&){failed=true;}
    require(failed && !Locator::GetSceneManagerService()->Playing() && GameObject::LiveCount()==before,
        "Parented dynamic body or leaked scene");
    require(original->Reparent(nullptr,false),"Physics unparent");
    const auto bytes=SceneSerializer{}.Snapshot(sample);
    auto play=PlaySession::Start(bytes,eye);
    auto& sim=play->Bodies().Simulation();
    auto* sphere=play->World().GetObjectByName("Drop sphere");
    auto* capsule=play->World().GetObjectByName("Drop capsule");
    require(play->Bodies().Count()==4 && sphere && capsule,"Missing physics bodies");
    require(Components::Capture(Components::physicsBody,*Components::physicsBody.Find(*sphere))==state,
        "Physics settings changed on load");
    auto* transform=sphere->GetComponent<TransformComponent>();
    play->Pause(true);
    play->Advance(.5f);
    require(transform->GetPosition().y==2.f,"Physics ran while paused");
    play->Step();
    require(transform->GetPosition().y<2.f && play->Ticks()==1,"Physics single step");
    play->Pause(false);
    bool enter=false,exit=false,contact=false;
    for(int i=1;i<180;++i){
        play->Advance(1.f/60.f);
        for(const auto& e:sim.Events()){
            if(e.a!=sphere->ObjectId() && e.b!=sphere->ObjectId())continue;
            if(e.trigger){
                enter|=e.phase==Physics::Phase::Begin;
                exit|=e.phase==Physics::Phase::End;
            }else if(e.phase==Physics::Phase::Begin)contact=true;
        }
    }
    const float y=transform->GetPosition().y;
    const float capY=capsule->GetComponent<TransformComponent>()->GetPosition().y;
    require(enter && exit && contact && std::abs(y+1.5f)<.03f && std::abs(capY+1.f)<.03f,"Drop test failed");
    const Physics::Vec3 start{-1.3f,4,0},end{-1.3f,-3,0};
    const auto hit=sim.Raycast(start,end);
    const auto trigger=sim.Raycast(start,end,2,0,true);
    require(hit && hit->id==sphere->ObjectId() && !sim.Raycast(start,end,2) && trigger &&
        trigger->id==play->World().GetObjectByName("Drop trigger")->ObjectId(),"Physics query filters");
    transform->Translate(-1.3f,3,0);
    play->Bodies().SyncEdits(sphere);
    require(sim.GetPose(sphere->ObjectId()).position.y==3.f,"Inspector teleport");
    play.reset();
    require(GameObject::LiveCount()==before && SceneSerializer{}.Snapshot(sample)==bytes,"Physics leaked to editor");
    std::ofstream("smoke-physics.txt")<<"180 ticks at 60 Hz. Sphere Y="<<y<<" capsule Y="<<capY
        <<"\nPause, step, trigger entry/exit, contact, filtered ray, teleport, snapshot and cleanup passed.\n";
}

inline void TestPlayerMovement(GameObject& eye){
    auto require=[](bool pass,const char* why){if(!pass)throw std::runtime_error(why);};
    Scene sample;
    auto* player=AddMovementCourse(sample,{0,0,0});
    const auto id=player->ObjectId();
    const auto bytes=SceneSerializer{}.Snapshot(sample);
    const auto before=GameObject::LiveCount();
    auto play=PlaySession::Start(bytes,eye);
    auto& sim=play->Bodies().Simulation();
    const auto* motor=play->Bodies().Player();
    require(motor && motor->Body()==id && play->Bodies().Count()==8,"Missing player capsule");
    auto tick=[&](){play->Advance(1.f/60.f);};
    for(int i=0;i<80;++i)tick();
    require(motor->Grounded(),"Player could not stand");
    auto* view=play->World().GetSceneCamera()->GetComponent<TransformComponent>();
    require(std::abs(view->GetPosition().y-sim.GetPose(id).position.y-.72f)<.001f,"Player camera height");
    play->input.forward=1;
    play->input.sprint=true;
    bool entered=false,exited=false;
    for(int i=0;i<90;++i){
        tick();
        if(i==0)require(sim.Velocity(id).z>6.f,"Sprint");
        for(const auto& e:sim.Events())if(e.trigger && (e.a==id || e.b==id)){
            entered|=e.phase==Physics::Phase::Begin;
            exited|=e.phase==Physics::Phase::End;
        }
    }
    const float stop=sim.GetPose(id).position.z;
    require(entered && exited && stop>4 && stop<4.3f && motor->Grounded(),"Checkpoint or wall collision");
    play->Pause(true);
    play->Advance(.5f);
    require(sim.GetPose(id).position.z==stop && !play->input.sprint,"Pause did not stop movement");
    play->Pause(false);
    play->input.jump=true;
    tick();
    require(!motor->Grounded() && !play->input.jump && sim.Velocity(id).y>4,"Jump");
    for(int i=0;i<35;++i){
        play->input.jump=true;
        tick();
    }
    require(!motor->Grounded() && sim.Velocity(id).y<0,"Wall or air jump");
    for(int i=0;i<60;++i)tick();
    require(motor->Grounded(),"Landing");
    play->input.reset=true;
    tick();
    require(std::abs(sim.GetPose(id).position.z)<.001f,"Reset to spawn");
    play->input.lookX=DirectX::XM_PIDIV2;
    play->input.forward=1;
    tick();
    require(sim.Velocity(id).x>3.9f && view->GetForward().x>.99f,"View-relative movement");
    play.reset();
    require(GameObject::LiveCount()==before && SceneSerializer{}.Snapshot(sample)==bytes,"Player scene changed");
    std::ofstream("smoke-player.txt")<<"Player capsule stopped at Z="<<stop
        <<"\nGround, sprint, trigger, wall, pause, jump, air jump rejection, landing, reset, camera and Stop passed.\n";
}

inline void TestFloors(Scene& document,GameObject& eye){
    auto require=[](bool pass,const char* why){if(!pass)throw std::runtime_error(why);};
    auto* ground=document.GetObjectByName("Rail bed");
    require(ground && Components::physicsBody.Find(*ground),"Default yard lost its floor collider");
    // Run a probe in a separate solver built from the reloaded document. Never step the editor.
    ScenePhysics yard(document);
    auto& sim=yard.Simulation();
    const auto hit=sim.Raycast({130,3,155},{130,-1,155});
    require(hit && hit->id==ground->ObjectId() && std::abs(hit->point.y+.01f)<.002f,"Yard coverage");
    require(!sim.Raycast({0,3,-100},{0,-1,-100}),"Floor extended beyond the visible slab");
    Physics::Settings sphere;
    sphere.shape=Physics::Shape::Sphere;
    sphere.movable=true;
    constexpr Physics::Id probe=0xffffffffffffffffULL;
    require(sim.Add(probe,sphere,{{2,3,-18}}),"Yard drop setup");
    for(int i=0;i<180;++i)sim.Step();
    const float yardY=sim.GetPose(probe).position.y;
    require(std::abs(yardY-.49f)<.03f,"Fell through default yard");

    Scene sample;
    auto* ball=new GameObject("Floor probe");
    sample.AddGameObject(ball);
    ball->GetComponent<TransformComponent>()->SetLocalPosition({12,4,-8});
    Components::physicsBody.Attach(*ball,false)->settings=sphere;
    require(ScenePhysics(sample).MissingStaticSupport(),"Missing floor warning");
    auto* platform=new GameObject("Rotated platform");
    sample.AddGameObject(platform);
    auto* t=platform->GetComponent<TransformComponent>();
    t->SetLocalScale({3,2,2});
    t->SetLocalPosition({10,1,0});
    t->SetLocalRotation({0,DirectX::XM_PIDIV2,0,1});
    auto& box=Components::physicsBody.Attach(*platform,false)->settings;
    box.trigger=true;
    box.mask=0;
    require(Physics::FitBox(box,{2,0,0},{1,0,2},true),"Fit flat mesh");
    const auto bytes=SceneSerializer{}.Snapshot(sample);
    auto session=PlaySession::Start(bytes,eye);
    require(!session->Bodies().MissingStaticSupport(),"False missing floor warning");
    for(int i=0;i<180;++i)session->Advance(1.f/60.f);
    auto& runtime=session->Bodies().Simulation();
    const float scaledY=runtime.GetPose(ball->ObjectId()).position.y;
    require(std::abs(scaledY-1.5f)<.03f,"Scaled floor failed after snapshot");
    require(!runtime.Raycast({10,3,0},{10,-1,0}),"Offset floor incorrectly centered at pivot");
    session.reset();
    require(SceneSerializer{}.Snapshot(sample)==bytes,"Floor test modified original");
    std::ofstream("smoke-floor.txt")<<"Yard sphere Y="<<yardY<<" scaled platform sphere Y="<<scaledY
        <<"\nYard bounds, missing support, offset, scale, rotation, planar fit and Stop passed.\n";
}
