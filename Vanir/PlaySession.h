#pragma once
#include "Scene.h"
#include "ScenePhysics.h"
#include "StationAudio.h"
#include "StationNavigation.h"
#include "SceneSerializer.h"
#include "SpinComponent.h"
#include "Graphics.h"
#include "Mesh.h"
#include "NameComponent.h"
#include <algorithm>
#include <cmath>
#include <deque>
#include <memory>

// One session owns the runtime scene, camera and the resources those objects use.
// Keep the document bound to its history, selection and navigation camera.
class PlaySession final {
    ResourceManager resources; // Destroyed last.
    GameObject camera{"Play camera"};
    Scene world;
    std::unique_ptr<ScenePhysics> physics;
    ResourceManager* originalResources=Locator::GetResourceManagerService();
    CameraComponent* originalCamera=Locator::GetSceneCameraService();
    SceneManager* scenes=Locator::GetSceneManagerService();
    Graphics* graphics=Locator::GetGraphicsService();
    bool originalGameView=graphics->gameView;
    int originalView=graphics->editorView;
    bool bound=false,paused=false;
    double remainder=0;
    unsigned long long ticks=0;
    static constexpr double interval=Physics::World::Interval;
    void Log(const char* label){
        if(events.size()==32)events.pop_front();
        events.emplace_back(std::to_string(ticks)+"   "+label);
    }
    void Tick(){
        constexpr float step=static_cast<float>(interval);
        auto* eye=camera.GetComponent<TransformComponent>();
        if(!physics->Player() && input.turn){
            auto rotation=eye->GetLocalRotationRadians();
            rotation.y=std::remainder(rotation.y+input.turn*step*1.6f,DirectX::XM_2PI);
            eye->SetLocalRotation(rotation);
        }
        if(!physics->Player() && (input.forward || input.side)){
            const auto forward=eye->GetForward(),right=eye->GetRight();
            const auto speed=step*9.f/(std::max)(1.f,std::hypot(input.forward,input.side));
            auto pos=eye->GetPosition();
            pos.x+=(forward.x*input.forward+right.x*input.side)*speed;
            pos.y+=(forward.y*input.forward+right.y*input.side)*speed;
            pos.z+=(forward.z*input.forward+right.z*input.side)*speed;
            eye->Translate(pos);
        }
        // A player drives nearby reactions. Free-camera previews use the eye instead.
        auto observer=eye->GetPosition();
        if(const auto* player=physics->Player()){
            const auto body=physics->Simulation().GetPose(player->Body()).position;
            observer={body.x,body.y,body.z};
        }
        for(auto* obj:world.GetObjects()){
            if(obj->GetToBeRemoved())continue;
            auto* model=obj->GetComponent<ModelComponent>();
            auto* mesh=model?model->GetMesh():nullptr;
            const auto* skin=mesh?mesh->Skin():nullptr;
            if(!skin || skin->playback.response<0){obj->RuntimeUpdate(step);continue;}
            const auto matrix=obj->GetComponent<TransformComponent>()->WorldNow();
            const auto delta=DirectX::XMVectorSubtract(matrix.r[3],DirectX::XMLoadFloat3(&observer));
            const float distance=DirectX::XMVectorGetX(DirectX::XMVector3Length(delta));
            const auto& controller=skin->controller;
            mesh->RequestResponse(controller.InRange(skin->playback,distance));
            obj->RuntimeUpdate(step);
            if(controller.entered || controller.exited || controller.marked){
                const auto& settings=skin->playback;
                const auto& name=skin->rig->clips[controller.active?settings.response:settings.clip].name;
                const auto prefix=obj->GetComponent<NameComponent>()->GetName()+" / "+name;
                if(controller.entered || controller.exited)Log((prefix+" / enter").c_str());
                if(controller.marked)Log((prefix+" / marker").c_str());
            }
        }
        world.Update(step);
        physics->Step(input);
        input.jump=input.reset=false;
        input.lookX=input.lookY=0;
        FollowPlayer();
        physics->Interact(world,camera,input.interact);
        input.interact=false;
        world.FixedUpdate(step);
        world.LateUpdate();
        navigation.Update(world,*physics);
        if(audio.Enabled()){
            const auto& p=eye->GetPosition();
            audio.Update({{p.x,p.y,p.z},eye->GetLocalRotationRadians().y},
                         physics->Simulation(),physics->Actions());
            if(Complete())audio.Suspend(true);
        }
        ++ticks;
        auto show=[&](const std::string& feedback){
            if(feedback.empty())return;
            notice=feedback;
            noticeUntil=ticks+120;
            Log(notice.c_str());
        };
        show(physics->Actions().Feedback());
        show(physics->Health().Feedback());
        if(selected && physics->Actions().Active(selected) && !physics->Simulation().GetSettings(selected))selected=0;
        for(const auto& event:physics->Simulation().Events()){
            if(event.phase==Physics::Phase::Stay)continue;
            const auto label=std::string(event.trigger?"Trigger ":"Contact ")+
                (event.phase==Physics::Phase::Begin?"begin  ":"end  ")+
                std::to_string(event.a)+" / "+std::to_string(event.b);
            Log(label.c_str());
        }
        scenes->SetPlayTime(static_cast<float>(ticks*interval));
    }
    PlaySession()=default;
    void Attach(const std::string& bytes,GameObject& editorCamera){
        auto* source=editorCamera.GetComponent<CameraComponent>();
        if(!source || scenes->Playing())throw std::runtime_error("Play needs an available editor camera.");
        auto* lens=new CameraComponent();
        camera.AddComponent(lens);
        camera.SetParentScene(&world);
        world.SetSceneCamera(&camera);
        auto* src=editorCamera.GetComponent<TransformComponent>();
        auto* eye=camera.GetComponent<TransformComponent>();
        eye->SetLocalPosition(src->GetPosition());
        eye->SetLocalRotation(src->GetLocalRotationRadians());
        lens->SetNear(source->GetNear());
        lens->SetFar(source->GetFar());
        lens->SetFOV(source->GetFOV_Radians());
        lens->SetOrthoHeight(source->OrthoHeight());
        camera.Initialize();
        camera.PostInitialize();
        camera.FixedUpdate(0);
        // From here on, every exception unwinds through the same destructor as Stop.
        bound=true;
        Locator::ProvideResourceService(&resources);
        Locator::ProvideRenderCameraService(lens);
        SceneSerializer reader;
        if(!reader.RestoreSnapshot(bytes,world))throw std::runtime_error(reader.error);
        world.ActivateScene();
        physics=std::make_unique<ScenePhysics>(world);
        if(physics->Player()){
            FollowPlayer();
            camera.FixedUpdate(0.f);
        }
        scenes->SetPlayScene(&world);
        if(physics->Actions().HasObjective()){
            drawColliders=false;
            audio.Attach(world,physics->Simulation());
            navigation.Attach(world,*physics);
        }
        graphics->gameView=true;
        graphics->editorView=0;
        Log("Play started");
    }
public:
    StationAudio audio;
    StationNavigation navigation;
    Physics::Command input;
    std::string notice;
    unsigned long long noticeUntil=0;
    void FollowPlayer(){
        if(const auto* player=physics->Player()){
            const auto pos=physics->Simulation().GetPose(player->Body()).position;
            auto* eye=camera.GetComponent<TransformComponent>();
            eye->SetLocalPosition({pos.x,pos.y+.72f,pos.z});
            eye->SetLocalRotation({player->Pitch(),player->Yaw(),0,1});
        }
    }
    std::deque<std::string> events;
    GameObject::Id selected=0;
    PlaySession(const PlaySession&)=delete;
    PlaySession& operator=(const PlaySession&)=delete;
    static std::unique_ptr<PlaySession> Start(const std::string& bytes,GameObject& editorCamera){
        std::unique_ptr<PlaySession> session(new PlaySession());
        session->Attach(bytes,editorCamera);
        return session;
    }
    ~PlaySession(){
        if(!bound)return;
        scenes->SetPlayScene(nullptr);
        Locator::ProvideRenderCameraService(originalCamera);
        Locator::ProvideResourceService(originalResources);
        graphics->editorView=originalView;
        graphics->gameView=originalGameView;
    }
    Scene& World(){return world;}
    ScenePhysics& Bodies(){return *physics;}
    bool drawColliders=true;
    bool Complete()const{return physics->Actions().Complete();}
    bool Paused()const{return paused;}
    unsigned long long Ticks()const{return ticks;}
    void Pause(bool value){
        if(Complete())return;
        paused=value;
        audio.Suspend(value);
        remainder=0;
        input={};
        Log(value?"Paused":"Resumed");
    }
    void Step(){
        if(!paused || Complete())return;
        input={};
        Tick();
        Log("Single step");
    }
    void Advance(float seconds){
        if(Complete() || paused || !std::isfinite(seconds) || seconds<=0)return;
        // Bound catch-up after a breakpoint, window drag or expensive first frame.
        remainder+=(std::min)(static_cast<double>(seconds),8*interval);
        while(remainder>=interval && !Complete()){
            Tick();
            remainder-=interval;
        }
    }
    void Inspect(GameObject* obj){
        selected=obj?obj->ObjectId():0;
        if(obj)Log("Inspecting runtime object");
    }
};
