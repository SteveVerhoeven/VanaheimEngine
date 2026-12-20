#pragma once
#include "HistorySmoke.h"

// Drive production commands in the disposable editor after the palette test.
namespace OrganisationSmoke {
using HistorySmoke::Check;
// A successful deserialize replaces the current resource pool. Use a private
// pool for the entire lifetime of every secondary scene, including duplicates.
struct ReloadScope {
    ResourceManager* original=Locator::GetResourceManagerService();
    ResourceManager temporary;
    ReloadScope(){Locator::ProvideResourceService(&temporary);}
    ~ReloadScope(){Locator::ProvideResourceService(original);}
};
inline void Run(int n,Scene& scene,InspectorUI& panel) try {
    if(n<76 || n>99)return;
    auto& h=panel.History();
    auto find=[&](const char* name){return scene.GetObjectByName(name);};
    static GameObject::Id bookmark=0,baseline=0;
    if(n==76){
        h.show=false;
        auto* a=Blockout::Place(scene,Blockout::Cube,{0,1,0},false);
        auto* b=Blockout::Place(scene,Blockout::Sphere,{2,1,0},false);
        Check(a && b,"create mixed meshes");
        a->GetComponent<NameComponent>()->SetName("Survey box");
        b->GetComponent<NameComponent>()->SetName("Survey sphere");
        scene.AddEmptyGameObject();
        auto* c=scene.GetObjects().back();
        c->GetComponent<NameComponent>()->SetName("Survey origin");
        bookmark=c->ObjectId();
        b->GetComponent<RenderComponent>()->SetCanRenderComponent(false);
        h.Commit();
        baseline=h.RevisionId();
        panel.SetHighlightedGameObject(c);
        panel.Select(b,true);
        panel.Select(a,true);
        Check(panel.SelectedMeshes().Mixed() && panel.Selection().size()==3,"mixed selection");
    }
    if(n>=77 && n<=79){
        auto* a=find("Survey box");
        auto* b=find("Survey sphere");
        auto* c=find("Survey origin");
        Check(a && b && c,"missing group");
        if(n==77)panel.EditGroup({1,0,0},true);
        else h.Restore(n==79);
        const float dx=n==78?0.f:1.f;
        auto x=[](GameObject* o){return o->GetComponent<TransformComponent>()->GetPosition().x;};
        Check(x(a)==dx && x(b)==2+dx && x(c)==dx && a->GetComponent<RenderComponent>()->GetCanRenderComponent() &&
            b->GetComponent<RenderComponent>()->GetCanRenderComponent()==(n!=78) &&
            (h.RevisionId()==baseline)==(n==78),"group translation, shared renderer or single undo");
        if(n==79)std::ofstream("smoke-qol03.txt")<<"VE-QOL-03 mixed meshes, empty, offset, renderer, single undo and redo passed\n";
    }
    if(n==80){
        auto* c=find("Survey origin");
        Check(c && h.ToggleFavourite(bookmark) && c->favourite,"bookmark");
        panel.SetHighlightedGameObject(c);
        c->GetComponent<NameComponent>()->SetName("Survey anchor");
        h.Commit();
        SceneSerializer io;
        Check(io.Serialize("smoke-favourites.Vanaheim",&scene),"save favourites");
        ReloadScope resources;
        Scene restored;
        Check(io.Deserialize("smoke-favourites.Vanaheim",&restored,nullptr),"save/reload favourites");
        auto* saved=restored.GetObjectByName("Survey anchor");
        Check(saved && saved->ObjectId()==bookmark && saved->favourite,"stable bookmark after rename");
        auto* copy=io.DuplicateBranch(restored,saved);
        Check(copy && copy->ObjectId()!=bookmark && !copy->favourite,"clone inherited favourite");
    }
    if(n==81){auto* box=find("Survey box");Check(box && h.ToggleFavourite(box->ObjectId()),"second favourite");}
    if(n==82){
        auto* saved=find("Survey anchor");
        Check(saved && h.Erase({saved}) && !find("Survey anchor") && !h.ToggleFavourite(bookmark),"stale favourite");
    }
    if(n==83){
        h.Restore(false);
        auto* saved=find("Survey anchor");
        Check(saved && saved->ObjectId()==bookmark && saved->favourite,"undo favourite deletion");
        panel.SetHighlightedGameObject(saved);
        std::ofstream("smoke-qol15.txt")<<"VE-QOL-15 rename, reload, duplicate, delete and undo passed\n";
    }
    if(n>=84 && n<88){
        auto* a=find("Survey box");
        auto* b=find("Survey sphere");
        auto* c=find("Survey anchor");
        Check(a && b && c,"folder objects");
        if(n==84){
            panel.SetHighlightedGameObject(a);
            panel.Select(b,true);
            Check(!h.SetFolder(panel.Selection(),"Survey//Invalid") &&
                h.SetFolder(panel.Selection(),"Survey/Markers"),"folder command");
        }
        if(n==85)h.Restore(false);
        if(n==86)h.Restore(true);
        const std::string path=n==85?"":"Survey/Markers";
        for(auto* obj:{a,b}){
            const auto pose=obj->GetComponent<TransformComponent>()->WorldNow();
            Check(obj->folder==path && !obj->Parent() &&
                DirectX::XMVectorGetX(pose.r[3])==(obj==a?1.f:3.f) &&
                obj->GetComponent<RenderComponent>()->GetCanRenderComponent(),"folder changed object");
        }
        Check(c->folder.empty(),"unselected folder");
        if(n==87){
            SceneSerializer io;
            const auto snapshot=io.Snapshot(scene);
            ReloadScope resources;
            Scene restored;
            Check(io.RestoreSnapshot(snapshot,restored),"folder reload");
            auto* saved=restored.GetObjectByName("Survey box");
            Check(saved && saved->folder==path && saved->ObjectId()==a->ObjectId() &&
                !saved->Parent() && saved->GetComponent<TransformComponent>()->GetPosition().x==1.f &&
                saved->GetComponent<RenderComponent>()->GetCanRenderComponent(),"folder snapshot");
            std::ofstream("smoke-qol16.txt")<<"VE-QOL-16 nested folder, undo, redo, world pose and reload passed\n";
        }
    }
    if(n>=88 && n<92){
        auto* a=find("Survey box");
        auto* b=find("Survey sphere");
        Check((a || n==91) && b,"lock targets");
        if(n==88){
            panel.SetHighlightedGameObject(a);
            Check(h.SetLock(a,true,false),"lock object");
        }
        if(n==89){
            panel.MoveGroup({22,0,0});
            panel.SetMeshRendering(false);
            Check(a->locked && a->GetComponent<TransformComponent>()->GetPosition().x==1.f &&
                a->GetComponent<RenderComponent>()->GetCanRenderComponent() &&
                !h.Attach({a},b) && !h.Erase({a,b}) && find("Survey sphere")==b,"locked mutation");
            SceneSerializer io;
            const auto snapshot=io.Snapshot(scene);
            ReloadScope resources;
            Scene restored;
            Check(io.RestoreSnapshot(snapshot,restored),"lock reload");
            auto* saved=restored.GetObjectByName("Survey box");
            Check(saved && saved->locked,"persistent lock");
        }
        if(n==90){
            h.show=false;
            Check(h.SetLock(a,false,false) && h.Erase({a}) && !find("Survey box"),"unlock and delete");
        }
        if(n==91){
            h.Restore(false);
            a=find("Survey box");
            Check(a && !a->locked,"undo unlocked deletion");
            panel.SetHighlightedGameObject(a);
            std::ofstream("smoke-qol17.txt")<<"VE-QOL-17 lock, blocked edits and deletion, reload, unlock and undo passed\n";
        }
    }
    if(n>=92 && n<96){
        auto* a=find("Survey box");
        auto* b=find("Survey sphere");
        Check(a && b,"visibility targets");
        if(n==92)Check(h.SetHidden({b},true) && b->Hidden() && !a->Hidden(),"editor hide");
        if(n==93){
            h.ToggleIsolation({a});
            Check(h.Isolated() && !a->Hidden() && find("Survey anchor")->Hidden(),"solo selection");
            SceneSerializer io;
            const auto snapshot=io.Snapshot(scene);
            ReloadScope resources;
            Scene restored;
            Check(io.RestoreSnapshot(snapshot,restored),"visibility reload");
            auto* sphere=restored.GetObjectByName("Survey sphere");
            auto* anchor=restored.GetObjectByName("Survey anchor");
            Check(sphere && sphere->Hidden() && anchor && !anchor->Hidden() &&
                sphere->GetComponent<RenderComponent>()->GetCanRenderComponent(),"hidden persistence or leaked isolation");
        }
        if(n==94){
            h.ClearIsolation();
            Check(!h.Isolated() && b->Hidden() && !find("Survey anchor")->Hidden(),"exit isolation");
        }
        if(n==95){
            h.Restore(false);
            Check(!b->Hidden() && b->GetComponent<RenderComponent>()->GetCanRenderComponent(),"undo hide");
            std::ofstream("smoke-qol18.txt")<<"VE-QOL-18 hide, isolate, reload, restore and renderer independence passed\n";
        }
    }
    if(n>=96){
        auto* a=find("Survey box");
        auto* b=find("Survey sphere");
        auto* c=find("Survey anchor");
        Check(a && b && c,"component targets");
        const auto& spin=Components::spin;
        if(n==96){
            Check(spin.Add(*a) && spin.Add(*b),"attach spin");
            spin.Find(*a)->degreesPerSecond=135.f;
            spin.Find(*b)->degreesPerSecond=30.f;
            panel.SetHighlightedGameObject(a);
            h.Commit();
        }
        Check(spin.Find(*a) && spin.Find(*b),"missing components");
        const auto clip=Components::Capture(spin,*spin.Find(*a));
        if(n==97){
            panel.SetHighlightedGameObject(b);
            Check(h.PasteProperties(spin,clip,{b,c}) && !spin.Find(*c),"matching paste");
        }
        if(n==98)h.Restore(false);
        if(n==99){
            h.Restore(true);
            Scene other;
            other.AddEmptyGameObject();
            auto bad=clip;
            bad.values.back()=99999.f;
            const auto prior=h.RevisionId();
            Check(!h.PasteProperties(spin,bad,{b}) && !h.PasteProperties(spin,clip,{other.GetObjects().back()})
                && prior==h.RevisionId(),"range or foreign target");
            EditorHistory trial;
            auto* target=other.GetObjects().back();
            Check(Components::health.Add(*target),"attach health");
            auto* health=Components::health.Find(*target);
            health->enabled=false;
            trial.Bind(&other);
            auto enable=Components::Capture(Components::health,*health);
            enable.values[0]=1;
            Check(!trial.PasteProperties(Components::health,enable,{target}) && !health->enabled &&
                !trial.Can(false),"missing player dependency rollback");
            h.show=false;
            std::ofstream("smoke-qol19.txt")<<"VE-QOL-19 matching paste, undo, redo, foreign target and dependency rollback passed\n";
        }
        Check(spin.Find(*b)->degreesPerSecond==((n==96 || n==98)?30.f:135.f),"component values");
    }
}catch(const std::exception& e){
    std::ofstream("smoke-errors.txt",std::ios::app)<<"Organisation "<<n<<" "<<e.what()<<std::endl;
}
}
