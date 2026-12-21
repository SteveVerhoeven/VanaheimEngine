#pragma once
#include "Blockout.h"
#include "ComponentRegistry.h"
#include "ControlHelp.h"
#include "EditorHistory.h"
#include "InspectorUI.h"
#include "Scene.h"

// One catalog and command path for every general-purpose Add Object surface.
namespace ObjectCreation {
enum class Id { Empty, Camera, Primitives, Point, Spot, Sun };
struct Entry { Id id; const char* label; const char* help; };
inline constexpr Entry entries[]={
    {Id::Empty,"Empty object","Add a transform without a mesh"},
    {Id::Camera,"Camera","Create a scene camera"},
    {Id::Primitives,"Primitives...","Open the primitive placement palette"},
    {Id::Point,"Point light","Create an omnidirectional light"},
    {Id::Spot,"Spot light","Create a cone-shaped light"},
    {Id::Sun,"Directional light","Create a directional light"}
};
inline bool revealCreated=false;
inline bool Execute(Scene& scene,InspectorUI& panel,const Entry& entry){
    if(entry.id==Id::Primitives){Blockout::open=true;return true;}
    auto& history=panel.History();
    history.Bind(&scene);
    GameObject* created=nullptr;
    const auto label=std::string("Create ")+entry.label;
    try{
        history.Group(label.c_str(),[&]{
            const auto before=scene.GetObjects().size();
            if(entry.id==Id::Empty)scene.AddEmptyGameObject();
            else if(entry.id==Id::Camera)scene.AddCamera();
            else{
                DirectX::XMFLOAT3 position{};
                if(auto* camera=scene.GetSceneCamera()){
                    if(auto* eye=camera->GetComponent<TransformComponent>()){
                        const auto origin=eye->GetPosition(),forward=eye->GetForward();
                        position={origin.x+5.f*forward.x,origin.y+5.f*forward.y,origin.z+5.f*forward.z};
                    }
                }
                const auto kind=entry.id==Id::Point?Components::Kind::Point:
                    entry.id==Id::Spot?Components::Kind::Spot:Components::Kind::Sun;
                created=scene.AddLight(kind,position);
            }
            if(!created && scene.GetObjects().size()==before+1)created=scene.GetObjects().back();
        });
        if(created){
            history.ClearIsolation();
            panel.SetHighlightedGameObject(created);
            revealCreated=true;
            return true;
        }
        history.message="Could not create object.";
    }catch(const std::exception& ex){history.message=ex.what();}
    history.show=true;
    return false;
}

inline void Report(const char* surface,int visible){
    const int expected=static_cast<int>(sizeof(entries)/sizeof(entries[0]));
    std::ofstream(visible==expected?"smoke-add-object-menus.txt":"smoke-errors.txt",std::ios::app)
        <<"Add Object "<<surface<<" visible="<<visible<<"/"<<expected
        <<" ok="<<(visible==expected)<<std::endl;
}
inline bool Visible(){
    if(!ImGui::IsItemVisible())return false;
    const auto a=ImGui::GetItemRectMin(),b=ImGui::GetItemRectMax();
    const auto clipMin=ImGui::GetWindowDrawList()->GetClipRectMin();
    const auto clipMax=ImGui::GetWindowDrawList()->GetClipRectMax();
    return (a.y+b.y)*.5f>=clipMin.y && (a.y+b.y)*.5f<=clipMax.y;
}
inline void Draw(Scene& scene,InspectorUI& panel,const char* probe=nullptr){
    int visible=0;
    for(const auto& entry:entries){
        const bool clicked=ControlHelp::Menu(entry.label,entry.help);
        if(Visible())++visible;
        if(clicked)Execute(scene,panel,entry);
    }
    if(probe)Report(probe,visible);
}
}
