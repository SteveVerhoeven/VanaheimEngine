#pragma once
#include "Blockout.h"
#include "EditorHistory.h"
#include "ExampleScenes.h"
#include <fstream>

// Use the live, disposable Courtyard after the example-scene round trip.
namespace HistorySmoke {
inline void Check(bool ok,const char* why){
    if(!ok)throw std::runtime_error(why);
}
inline void Run(int frame,Scene& scene,InspectorUI& panel) try {
    if(frame<38 || frame>42)return;
    auto& h=panel.History();
    h.Bind(&scene);
    Examples::open=false;
    h.show=true;
    const auto origin=ImGui::GetMainViewport()->Pos;
    ImGui::SetNextWindowPos({origin.x+8,origin.y+92},ImGuiCond_Always);
    ImGui::SetNextWindowSize({278,264},ImGuiCond_Always);
    auto find=[&](const char* name){return scene.GetObjectByName(name);};
    if(frame==38){
        const auto initial=h.RevisionId();
        h.Group("Create two markers",[&]{
            auto* root=Blockout::Place(scene,Blockout::Cube,{1.f,.5f,-1.5f},true);
            Check(root!=nullptr,"create cube");
            root->GetComponent<NameComponent>()->SetName("Marker stand");
            h.Commit();
            auto* child=Blockout::Place(scene,Blockout::Sphere,{0,1,0},false);
            Check(child && child->Reparent(root,false),"create child");
            child->GetComponent<NameComponent>()->SetName("Marker top");
        });
        auto* root=find("Marker stand");
        auto* child=find("Marker top");
        Check(root && child && child->Parent()==root,"create hierarchy");
        const auto old=root->Lifetime();
        panel.SetHighlightedGameObject(root);
        h.Restore(false);
        Check(h.RevisionId()==initial && !find("Marker stand") && !find("Marker top") &&
            old.expired() && panel.Selection().empty(),"undo group or stale selection");
        Check(!h.Attach({find("Low cover")},root) && !h.Erase({root,find("Low cover")}),"parked reference");
        h.Restore(true);
        Check(find("Marker stand")==root && find("Marker top")==child && child->Parent()==root &&
            !root->Lifetime().expired() && old.expired() && panel.Selection().empty(),"restore references");
        panel.SetHighlightedGameObject(root);
        return;
    }
    auto* a=find("Marker stand");
    auto* b=find("Marker top");
    if(frame==42){
        Check(!a && !b,"unexpected objects after delete");
        h.Restore(false);
        a=find("Marker stand");b=find("Marker top");
        Check(a && b && b->Parent()==a && h.Can(true),"undo delete");
        h.Group("No change",[]{});
        Check(h.Can(true),"no-op discarded redo");
        h.Group("Raise marker",[&]{b->GetComponent<TransformComponent>()->Translate(0,1.5f,0);});
        Check(!h.Can(true),"branch retained redo");
        SceneSerializer io;
        const auto id=a->ObjectId();
        auto old=a->Lifetime();
        panel.SetHighlightedGameObject(a);
        Check(io.Serialize("smoke-history-group.Vanaheim",&scene) &&
            io.Deserialize("smoke-history-group.Vanaheim",&scene,&panel),"reload");
        h.Bind(&scene);
        a=find("Marker stand");b=find("Marker top");
        Check(old.expired() && panel.Selection().empty() && !h.Can(false) && !h.Can(true) && a && b &&
            a->ObjectId()==id && b->Parent()==a && Components::spin.Find(*a) && Components::spin.Find(*b) &&
            b->GetComponent<TransformComponent>()->GetPosition().y==1.5f,"scene isolation or persistence");
        panel.SetHighlightedGameObject(a);
        h.Group("Move marker",[&]{a->GetComponent<TransformComponent>()->Translate(1,.5f,-2);});
        h.Restore(false);
        Check(h.Can(true),"expected redo before external edit");
        h.MarkExternal();
        Check(!h.Can(true) && h.Dirty(),"external edit retained redo");
        std::ofstream("smoke-qol09.txt")<<"VE-QOL-09 grouped create transform component delete, references, redo invalidation and reload passed\n";
        return;
    }
    Check(a && b,"markers missing");
    const auto before=h.RevisionId();
    if(frame==39){
        h.Group("Transform markers",[&]{
            a->GetComponent<TransformComponent>()->Translate(1.7f,.5f,-1.5f);
            h.Group("Scale top",[&]{b->GetComponent<TransformComponent>()->Scale(1.3f,1.3f,1.3f);});
        });
        h.Restore(false);
        Check(h.RevisionId()==before && a->GetComponent<TransformComponent>()->GetPosition().x==1.f &&
            b->GetComponent<TransformComponent>()->GetScale().x==1.f,"undo transforms");
        h.Restore(true);
        Check(a->GetComponent<TransformComponent>()->GetPosition().x==1.7f &&
            b->GetComponent<TransformComponent>()->GetScale().x==1.3f,"redo transforms");
    }else if(frame==40){
        h.Group("Add Spin to both",[&]{
            for(auto* obj:{a,b})Check(Components::spin.Add(*obj),"attach Spin");
        });
        h.Restore(false);
        Check(h.RevisionId()==before && !Components::spin.Find(*a) && !Components::spin.Find(*b),"undo Spin");
        h.Restore(true);
        Check(Components::spin.Find(*a) && Components::spin.Find(*b),"redo Spin");
        panel.Select(b,true);
    }else{
        Check(h.Erase({a,b}) && panel.Selection().empty(),"delete group");
        h.Restore(false);
        Check(h.RevisionId()==before && find("Marker stand")==a && find("Marker top")==b &&
            b->Parent()==a && Components::spin.Find(*b),"undo delete group");
        h.Restore(true);
        Check(!find("Marker stand") && !find("Marker top"),"redo delete group");
    }
}catch(const std::exception& ex){
    std::ofstream("smoke-errors.txt",std::ios::app)<<"VE-QOL-09 frame "<<frame<<" "<<ex.what()<<std::endl;
}
}
