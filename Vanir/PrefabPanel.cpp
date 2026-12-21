#include "VanirPCH.h"
#include "PrefabPanel.h"
#include "PrefabAsset.h"
#include "SceneSerializer.h"
#include "EditorSession.h"
#include "AssetShelf.h"
#include "Blockout.h"
#include "Vanir.h"
#include <fstream>
#include <algorithm>
#include <cmath>

namespace PrefabPanel {
namespace fs=std::filesystem;
namespace {
const fs::path directory="../Game/Assets/Prefabs";
std::string status="Select a hierarchy root to create a prefab.";
fs::path last;
char name[64]{};
auto& Panel(){return *Locator::GetEditorService()->GetUI<InspectorUI>();}
auto& World(){return *Locator::GetSceneManagerService()->GetActiveGameScene();}
GameObject* Root(GameObject* item){
    for(auto* obj=item;obj;obj=obj->Parent())if(!obj->prefab.source.empty())return obj;
    return nullptr;
}

void Editable(GameObject& root){
    for(auto* item:World().GetObjects()){
        for(auto* ancestor=item;ancestor;ancestor=ancestor->Parent()){
            if(ancestor!=&root)continue;
            if(item->locked || item->GetToBeRemoved() || item==World().GetSceneCamera())
                throw std::runtime_error("Unlock all members and finish pending deletes first.");
            break;
        }
    }
}

void Publish(GameObject& root,const std::string& title,bool replace){
    Editable(root);
    if(!EditorSession::Get().CanWrite())throw std::runtime_error("This editor is read-only.");
    if(!replace && (title.empty() || title.front()==' ' || title.back()==' ' ||
        title.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 _-")!=std::string::npos))
        throw std::runtime_error("Use letters, numbers, spaces, underscores or dashes.");
    if(!replace)fs::create_directories(directory);
    auto& history=Panel().History();
    history.Bind(&World());
    history.Group(replace?"Apply prefab":"Create prefab",[&]{
        PrefabAsset::Publish(World(),root,directory/(title+".prefab"),replace);
    });
    last=root.prefab.source;
    status=replace?"Source updated. Refresh other instances to inherit the changes.":
        "Created "+last.filename().string()+". The selected branch is linked.";
}

GameObject* Insert(const fs::path& path,const DirectX::XMFLOAT3& position,
                   GameObject* old=nullptr,bool revert=false){
    if(old)Editable(*old);
    auto& history=Panel().History();
    history.Bind(&World());
    GameObject* result=nullptr;
    history.Group(!old?"Instantiate prefab":revert?"Revert prefab":"Refresh prefab",[&]{
        // Stage and validate the entire replacement before parking the old
        // hierarchy. History owns both versions for a single undo/redo step.
        result=PrefabAsset::Instantiate(World(),path,old,revert);
        result->GetComponent<TransformComponent>()->Translate(position);
        if(old && !history.Erase({old})){
            history.Erase({result});
            throw std::runtime_error("The instance could not be replaced.");
        }
    });
    history.ClearIsolation();
    Panel().SetHighlightedGameObject(result);
    last=result->prefab.source;
    status=!old?"Placed a linked instance.":revert?"Restored source values. Placement kept.":
        "Refreshed source and nested links. Local edits kept.";
    return result;
}

GameObject* Refresh(GameObject& root,bool revert=false){
    const auto position=root.GetComponent<TransformComponent>()->GetPosition();
    const fs::path source=root.prefab.source;
    return Insert(source,position,&root,revert);
}

template<class Action> void Run(Action action){
    try{action();}
    catch(const std::exception& e){status=e.what();open=true;}
}
}

void Place(const fs::path& path,const DirectX::XMFLOAT3& position){
    Run([&]{Insert(path,position);});
}

void Draw(){
    if(!open)return;
    const bool smoke=GetEnvironmentVariableA("VANAHEIM_SMOKE",nullptr,0)!=0;
    if(smoke){
        auto origin=ImGui::GetMainViewport()->Pos;
        ImGui::SetNextWindowPos({origin.x+14,origin.y+122});
        ImGui::SetNextWindowFocus();
    }
    ImGui::SetNextWindowSize({315,320},ImGuiCond_FirstUseEver);
    if(ImGui::Begin("Prefabs",&open)){
        auto* selection=Panel().GetHighlightedCameraGameobject();
        auto* root=Root(selection);
        ImGui::TextDisabled("CREATE FROM SELECTION");
        ImGui::SetNextItemWidth(-1);
        ImGui::InputTextWithHint("##prefab-name","New prefab name",name,sizeof(name));
        const bool writable=EditorSession::Get().CanWrite();
        ImGui::BeginDisabled(!selection || !writable || !name[0]);
        if(ImGui::Button("Create prefab"))Run([&]{Publish(*selection,name,false);});
        ImGui::EndDisabled();
        ImGui::SameLine();
        const auto source=root?fs::path(root->prefab.source):last;
        ImGui::BeginDisabled(source.empty());
        if(ImGui::Button("Instantiate"))Place(source,Shelf::Placement(-1,-1));
        ImGui::EndDisabled();
        ImGui::Separator();
        ImGui::TextDisabled("LINKED INSTANCE");
        if(root){
            ImGui::TextWrapped("%s",root->GetComponent<NameComponent>()->GetName().c_str());
            ImGui::TextWrapped("%s",source.filename().string().c_str());
        }else ImGui::TextWrapped("Drop a prefab from the Content Browser or select a linked object.");
        ImGui::BeginDisabled(!root);
        if(ImGui::Button("Refresh"))Run([&]{Refresh(*root);});
        if(ImGui::IsItemHovered())ImGui::SetTooltip("Load source changes and keep local overrides");
        ImGui::SameLine();
        if(ImGui::Button("Revert"))ImGui::OpenPopup("Revert overrides?");
        ImGui::SameLine();
        ImGui::BeginDisabled(!writable);
        if(ImGui::Button("Apply to source"))ImGui::OpenPopup("Update source?");
        ImGui::EndDisabled();
        ImGui::EndDisabled();
        for(bool apply:{false,true}){
            if(ImGui::BeginPopupModal(apply?"Update source?":"Revert overrides?",nullptr,
                                     ImGuiWindowFlags_AlwaysAutoResize)){
                ImGui::TextUnformatted(apply?"Replace the prefab on disk? Undo only changes the scene.":
                    "Discard local edits and restore the source at this position?");
                if(ImGui::Button("Cancel"))ImGui::CloseCurrentPopup();
                ImGui::SameLine();
                if(ImGui::Button(apply?"Update":"Revert") && root){
                    ImGui::CloseCurrentPopup();
                    Run([&]{if(apply)Publish(*root,"",true);else Refresh(*root,true);});
                }
                ImGui::EndPopup();
            }
        }
        ImGui::Separator();
        ImGui::TextWrapped("%s",status.c_str());
        ImGui::TextDisabled("Game / Assets / Prefabs");
    }
    ImGui::End();
}

// These commands run against real GPU-backed primitives in the isolated
// WARP package, after the editor and scene-tab regression passes.
void Smoke(int frame) try {
    if(frame<122 || frame>130 || !GetEnvironmentVariableA("GITHUB_ACTIONS",nullptr,0))return;
    static GameObject *post=nullptr,*mast=nullptr,*copy=nullptr;
    const auto asset=directory/"Watchpost.prefab";
    const auto nested=directory/"Signal-mast.prefab";
    auto check=[frame](bool ok,const char* result){
        if(!ok)throw std::runtime_error(result);
        std::ofstream("smoke-qol05.txt",std::ios::app)<<frame<<" "<<result<<" passed\n";
    };
    auto child=[](GameObject* parent)->GameObject*{
        for(auto* obj:World().GetObjects())if(obj->Parent()==parent)return obj;
        return nullptr;
    };
    auto scale=[](GameObject* obj){return obj->GetComponent<TransformComponent>()->GetScale();};
    auto label=[](GameObject* obj){return obj->GetComponent<NameComponent>()->GetName();};
    auto& history=Panel().History();
    open=true;
    if(frame==122){
        EditorSession::Get().OpenTab();
        auto* eye=World().GetSceneCamera();
        auto* view=eye->GetComponent<TransformComponent>();
        view->Translate(-1.6f,3.8f,-8.f);
        view->Rotate(16,0,0);
        eye->FixedUpdate(0.f);
        post=Blockout::Place(World(),Blockout::Cube,{-1.45f,0,0},true);
        mast=Blockout::Place(World(),Blockout::Cylinder,{0,1,0},false);
        check(post && mast && mast->Reparent(post,false),"parent primitives");
        post->GetComponent<NameComponent>()->SetName("Watchpost");
        mast->GetComponent<NameComponent>()->SetName("Signal mast");
        mast->GetComponent<TransformComponent>()->Scale(.35f,1.f,.35f);
        Panel().SetHighlightedGameObject(mast);
        strcpy_s(name,"Signal-mast");
        Publish(*mast,name,false);
        check(PrefabAsset::IsHierarchy(nested),"create nested asset");
    }
    if(!post || !mast)return;
    if(frame==123){
        Panel().SetHighlightedGameObject(post);
        strcpy_s(name,"Watchpost");
        Publish(*post,name,false);
        check(PrefabAsset::IsHierarchy(asset) && !mast->prefab.source.empty(),"create parent with nested reference");
    }
    if(frame==124){
        copy=Insert(asset,{1.45f,0,0});
        check(copy!=post && child(copy) && child(copy)->prefab.source==mast->prefab.source &&
              Components::physicsBody.Find(*copy),"instantiate hierarchy and registered physics");
    }
    if(!copy)return;
    if(frame==125){
        copy->GetComponent<NameComponent>()->SetName("East post");
        copy->GetComponent<TransformComponent>()->Scale(1.45f,1.f,1.f);
        history.Commit();
        status="Local edits on East post. Name and width differ from the source.";
    }
    if(frame==126){
        mast->GetComponent<TransformComponent>()->Scale(.35f,2.f,.35f);
        Publish(*mast,"",true);
        post->GetComponent<TransformComponent>()->Scale(1.f,1.3f,1.f);
        Publish(*post,"",true);
        bool stale=false;
        try{Publish(*copy,"",true);}catch(const std::exception&){stale=true;}
        check(stale,"reject stale source overwrite");
        Panel().SetHighlightedGameObject(post);
        status="Updated mast and base. East post still has its local edits.";
    }
    if(frame==127){
        copy=Refresh(*copy);
        check(label(copy)=="East post" && scale(copy).x==1.45f && scale(copy).y==1.3f &&
              child(copy) && scale(child(copy)).y==2.f,"merge overrides and nested changes");
        history.Restore(false);
        check(World().GetObjectByName("East post") && scale(World().GetObjectByName("East post")).y==1.f,"undo refresh");
        history.Restore(true);
        check(World().GetObjectByName("East post")==copy,"redo refresh");
        Panel().SetHighlightedGameObject(copy);
    }
    if(frame==128){
        SceneSerializer io;
        const std::string path="smoke-prefab.Vanaheim";
        Panel().SetHighlightedGameObject(nullptr);
        check(io.Serialize(path,&World()) && io.Deserialize(path,&World(),&Panel()),"scene disk round trip");
        history.Bind(&World());
        copy=World().GetObjectByName("East post");
        post=World().GetObjectByName("Watchpost");
        mast=post?child(post):nullptr;
        check(copy && mast && child(copy) && child(copy)->prefab.source==nested.generic_string() &&
              !copy->prefab.baseline.empty(),"reload instance and nested link");
        copy=Refresh(*copy);
        check(scale(copy).x==1.45f && label(copy)=="East post","reload overrides");
        status="Reopened scene. Both instances and the nested mast are linked.";
    }
    if(frame==129){
        copy=Refresh(*copy,true);
        check(label(copy)=="Watchpost" && scale(copy).x==1.f &&
              copy->GetComponent<TransformComponent>()->GetPosition().x==1.45f,"revert while keeping placement");
    }
    if(frame==130){
        const auto count=World().GetObjects().size();
        const auto saved=mast->prefab.source;
        mast->prefab.source=asset.generic_string();
        bool cycle=false;
        try{PrefabAsset::Publish(World(),*post,asset,true);}catch(const std::exception&){cycle=true;}
        mast->prefab.source=saved;
        check(cycle && PrefabAsset::IsHierarchy(asset),"reject cycle before publication");
        const auto moved=directory/"temporary-missing.prefab";
        fs::rename(nested,moved);
        bool missing=false;
        try{Refresh(*copy);}catch(const std::exception&){missing=true;}
        fs::rename(moved,nested);
        check(missing && World().GetObjects().size()==count && child(copy),"missing nested file preserves live objects");
        copy=Refresh(*copy);
        check(child(copy) && World().GetObjects().size()==count,"source remains usable");
        status="Verified nested links, overrides, undo, reload and revert.";
    }
}catch(const std::exception& ex){
    std::ofstream("smoke-errors.txt",std::ios::app)<<"VE-QOL-05 "<<frame<<" "<<ex.what()<<std::endl;
}
}
