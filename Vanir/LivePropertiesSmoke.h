#pragma once
#include "LiveProperties.h"
#include "Blockout.h"
#include "EditorSession.h"
#include "Vanir.h"
#include <fstream>
#include <limits>

// Scripted input in a new disposable tab after the browser/painting suite.
namespace LiveSmoke {
inline ImVec2 applyPoint{};
inline GameObject::Id baseline=0,afterApply=0;
inline void Check(bool ok,const char* why){
    if(!ok)throw std::runtime_error(why);
}
inline void Log(int frame,const char* reason){
    std::ofstream("smoke-errors.txt",std::ios::app)<<"VE-QOL-07 frame "<<frame<<" "<<reason<<std::endl;
}
inline void Input(int next){
    if(next<164 || next>165 || !GetEnvironmentVariableA("GITHUB_ACTIONS",nullptr,0))return;
    auto& io=ImGui::GetIO();
    io.AddMousePosEvent(applyPoint.x,applyPoint.y);
    io.AddMouseButtonEvent(0,next==164);
}
inline bool Matches(Scene& scene,bool applied){
    auto* a=scene.GetObjectByName("Rotor");
    auto* b=scene.GetObjectByName("Beacon");
    if(!a || !b)return false;
    auto* t=a->GetComponent<TransformComponent>();
    auto* spin=a->GetComponent<SpinComponent>();
    const auto p=t->GetPosition();
    return spin && spin->enabled && spin->degreesPerSecond==(applied?120.f:45.f) &&
        p.x==(applied?1.5f:-1.5f) && p.y==1 && p.z==0 && t->GetLocalRotationRadians().y==0 &&
        a->GetComponent<RenderComponent>()->GetCanRenderComponent() &&
        b->GetComponent<RenderComponent>()->GetCanRenderComponent();
}
inline void Editor(int frame,Vanir& editor,InspectorUI& panel) try {
    if(frame<157 || frame>174 || !GetEnvironmentVariableA("GITHUB_ACTIONS",nullptr,0))return;
    auto& h=panel.History();
    if(frame==157)Check(EditorSession::Get().OpenTab(),"open test document");
    auto& scene=*Locator::GetSceneManagerService()->GetActiveGameScene();
    if(frame==157){
        auto* eye=scene.GetSceneCamera();
        auto* view=eye->GetComponent<TransformComponent>();
        view->Translate(0,2.4f,-6);
        view->Rotate(12,0,0);
        eye->FixedUpdate(0.f);
        auto* a=Blockout::Place(scene,Blockout::Cube,{-1.5f,1,0},false);
        auto* b=Blockout::Place(scene,Blockout::Cone,{0,1,0},false);
        auto* c=Blockout::Place(scene,Blockout::Sphere,{0,-.25f,0},false);
        Check(a && b && c && Components::spin.Add(*a),"create spin fixture");
        a->GetComponent<NameComponent>()->SetName("Rotor");
        b->GetComponent<NameComponent>()->SetName("Beacon");
        c->locked=true;
        a->GetComponent<TransformComponent>()->Scale(1.7f,.5f,.5f);
        panel.SetHighlightedGameObject(a);
        h.Bind(&scene);h.Commit();h.MarkSaved();
        baseline=h.RevisionId();
        Check(Matches(scene,false),"initial state");
        editor.RequestPlay();
    }else if(frame==161){
        Check(!Locator::GetSceneManagerService()->Playing() && Matches(scene,false) &&
              !h.Dirty() && h.RevisionId()==baseline,"Stop must discard all temporary edits");
        editor.RequestPlay();
    }else if(frame==169){
        Check(Matches(scene,true) && h.Dirty() && h.RevisionId()!=baseline &&
            panel.GetHighlightedCameraGameobject()==scene.GetObjectByName("Rotor"),"Stop after Apply");
        afterApply=h.RevisionId();
    }else if(frame==170){
        h.Restore(false);
        Check(Matches(scene,false) && h.RevisionId()==baseline && !h.Dirty(),"one undo restores source");
    }else if(frame==172){
        h.Restore(true);
        Check(Matches(scene,true) && h.RevisionId()==afterApply && h.Dirty(),"redo applied fields");
    }else if(frame==174){
        panel.SetHighlightedGameObject(nullptr);
        SceneSerializer io;
        const std::string path="smoke-live.Vanaheim";
        Check(io.Serialize(path,&scene) && io.Deserialize(path,&scene,&panel) &&
              Matches(scene,true),"save and reopen applied fields only");
        h.Bind(&scene);
        std::ofstream("smoke-qol07.txt")<<"Stop discard, locked object, invalid input, selected edits only, "
            "Apply button, simulation isolation, render matrix, grouped undo/redo and reload passed"<<std::endl;
    }
    // Check the first rendered frame after Stop. Allow the usual editor
    // fixed step after each scripted history command before its capture.
    if(frame==169 || frame==171 || frame==173){
        auto* rotor=scene.GetObjectByName("Rotor");
        Check(rotor!=nullptr,"lost render target");
        auto* t=rotor->GetComponent<TransformComponent>();
        Check(t->GetWorld()._41==t->GetPosition().x && t->GetWorld()._42==t->GetPosition().y &&
              t->GetWorld()._43==t->GetPosition().z,"render matrix does not match inspector");
    }
}catch(const std::exception& e){Log(frame,e.what());}

inline void Runtime(int frame,PlaySession& play,LiveProperties& edits) try {
    if(frame<158 || frame>168 || !GetEnvironmentVariableA("GITHUB_ACTIONS",nullptr,0))return;
    auto& scene=play.World();
    auto& source=*Locator::GetSceneManagerService()->GetActiveGameScene();
    auto* a=scene.GetObjectByName("Rotor");
    auto* b=scene.GetObjectByName("Beacon");
    auto* locked=scene.GetObjectByName("Sphere");
    Check(a && b && locked && a->ObjectId()==play.selected,"selection did not survive Play");
    if(frame==158 || frame==162){
        play.Pause(true);
        Check(!edits.Pending(play.selected) && Matches(scene,false),"new session inherited edits");
        Check(!edits.Position(play,*locked,{0,0,0}) &&
              !edits.Spin(play,*a,true,std::numeric_limits<float>::quiet_NaN()) &&
              !edits.Position(play,*a,{100001,0,0}) && !edits.Pending(play.selected),"invalid input or lock accepted");
    }else if(frame==159){
        Check(edits.Position(play,*a,{2,1,0}) && edits.Spin(play,*a,false,-90.f) &&
              edits.Visible(*a,false) && !a->GetComponent<RenderComponent>()->GetCanRenderComponent() &&
              Matches(source,false),"preview changed the source");
    }else if(frame==163){
        // Movement on Y and rotation come from the runtime, only X and speed
        // are authored. A separate object's pending edit must stay private.
        a->GetComponent<TransformComponent>()->Translate(-1.5f,1.5f,0);
        Check(edits.Position(play,*a,{1.5f,1.5f,0}) && edits.Spin(play,*a,true,120.f) &&
              edits.Visible(*b,false),"edit selected properties");
        play.Step();
        Scene other;
        Check(a->GetComponent<TransformComponent>()->GetLocalRotationRadians().y!=0 &&
              !edits.Apply(other,play) && Matches(source,false),"simulation or document mismatch");
    }else if(frame==166){
        Check(edits.Applied(play.selected) && !edits.Pending(play.selected) && edits.Pending(b->ObjectId()) &&
              Matches(source,true),"Apply must copy only authored fields of the selection");
    }else if(frame==167){
        Check(edits.Spin(play,*a,false,300.f) && edits.Position(play,*a,{-2,1,0}),"preview after Apply");
    }
}catch(const std::exception& e){Log(frame,e.what());}
}
