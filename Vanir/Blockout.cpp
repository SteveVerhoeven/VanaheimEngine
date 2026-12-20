#include "VanirPCH.h"
#include "Blockout.h"
#include "EditorHistory.h"
#include "AssetShelf.h"
#include "StaticAsset.h"
#include "Vanir.h"
#include "Graphics.h"
#include "ControlHelp.h"
#include <fstream>

namespace Blockout {
using DirectX::XMFLOAT3;
static std::string status;

GameObject* Place(Scene& scene,Shape shape,XMFLOAT3 center,bool solid){
    if(shape<0 || shape>=Count)return nullptr;
    auto mesh=Generate(shape);
    Assets::Part part;
    part.name=names[shape];
    for(unsigned n=2;scene.GetObjectByName(part.name);++n)
        part.name=std::string(names[shape])+" "+std::to_string(n);
    const XMFLOAT3 colors[]={{.72f,.81f,.9f},{.9f,.53f,.22f},{.25f,.7f,.73f},{.56f,.71f,.94f},
        {.94f,.66f,.28f},{.38f,.46f,.55f},{.43f,.74f,.64f},{.8f,.42f,.31f}};
    for(const auto& item:mesh.vertices){
        Vertex_Input vertex{};
        vertex.Position={item.position.x,item.position.y,item.position.z};
        vertex.Normal={item.normal.x,item.normal.y,item.normal.z};
        vertex.Color=colors[shape];
        vertex.UV={item.u,item.v};
        part.vertices.push_back(vertex);
    }
    part.indices=std::move(mesh.indices);
    auto* obj=Assets::Place(scene,part,center);
    if(obj && solid){
        auto& body=Components::physicsBody.Attach(*obj,false)->settings;
        body.halfX=body.halfY=body.halfZ=body.radius=.5f;
        body.height=1.f;
        if(shape==Sphere)body.shape=Physics::Shape::Sphere;
        else if(shape==Capsule)body.shape=Physics::Shape::Capsule;
        else{
            body.shape=Physics::Shape::Box;
            if(shape==Plane)body.halfY=.025f;
            if(shape==Square || shape==Circle)body.halfZ=.025f;
        }
    }
    return obj;
}

void Create(Shape shape,float u,float v){
    if(shape<0 || shape>=Count)return;
    auto* editor=Locator::GetEditorService();
    auto* panel=editor->GetUI<InspectorUI>();
    auto& history=panel->History();
    auto* scene=Locator::GetSceneManagerService()->GetActiveGameScene();
    if(Locator::GetGraphicsService()->gameView){status="Exit Game view to build.";return;}
    auto at=Shelf::Placement(u,v);
    if(u>=0)at.y+=shape==Plane?.001f:shape==Capsule?1.f:.5f;
    const float step=editor->GetUI<ViewportUI>()->PlacementStep();
    at={Snap(at.x,step),Snap(at.y,step),Snap(at.z,step)};
    history.Bind(scene);
    history.Commit();
    if(auto* obj=Place(*scene,shape,at,collider)){
        history.ClearIsolation();
        panel->SetHighlightedGameObject(obj);
        history.Label("Create primitive");
        history.Commit();
        status="Added "+obj->GetComponent<NameComponent>()->GetName();
    }else status="Mesh upload failed.";
}

void Palette(){
    if(!open)return;
    ImGui::SetNextWindowSize({246,310},ImGuiCond_FirstUseEver);
    if(ControlHelp::Smoke()){
        auto pos=ImGui::GetMainViewport()->Pos;
        ImGui::SetNextWindowPos({pos.x+6,pos.y+55});
        ImGui::SetNextWindowSize({214,312});
    }
    if(ImGui::Begin("Primitives",&open,ImGuiWindowFlags_NoSavedSettings)){
        ImGui::TextWrapped("Click to add in front of you or drag into Viewport.");
        ImGui::Separator();
        const float width=(ImGui::GetContentRegionAvail().x-ImGui::GetStyle().ItemSpacing.x)*.5f;
        for(int i=0;i<Count;++i){
            if(i%2)ImGui::SameLine();
            if(ImGui::Button(names[i],{width,ImGui::GetFrameHeight()*1.25f}))Create(Shape(i));
            if(ImGui::BeginDragDropSource()){
                ImGui::SetDragDropPayload("VE_PRIMITIVE",&i,sizeof(i));
                ImGui::TextUnformatted(names[i]);
                ImGui::EndDragDropSource();
            }
        }
        ImGui::Checkbox("Static collider",&collider);
        ImGui::TextWrapped("Sphere and capsule use round bodies. Others use boxes.");
        ImGui::TextDisabled("Snap or Ctrl to align");
        ImGui::TextWrapped("%s",status.c_str());
    }
    ImGui::End();
}
}

#include "CameraTools.h"
#include "EditorLayout.h"
namespace Blockout {
static void Require(bool ok,const char* message){
    if(!ok)throw std::runtime_error(message);
}

// Runs only in the disposable packaged editor after all baseline comparisons.
void Smoke(int frame,Scene& scene,InspectorUI& panel) try {
    if(frame<27 || frame>33)return;
    auto& history=panel.History();
    auto* eye=scene.GetSceneCamera();
    auto* view=eye->GetComponent<TransformComponent>();
    SceneSerializer io;
    if(frame==27){
        panel.SetHighlightedGameObject(nullptr);
        Scene empty;
        Require(io.RestoreSnapshot(io.Snapshot(empty),scene),"Clear smoke scene");
        history.Bind(&scene);
        view->Translate(0,3,-8);
        view->Rotate(16,0,0);
        eye->FixedUpdate(0.f);
        open=true;
        collider=true;
        editorLayout.transform=false;
        for(int i=0;i<Count;++i){
            const auto shape=Shape(i);
            const float x=(float(i%4)-1.5f)*1.75f;
            const float y=shape==Plane?0.f:shape==Capsule?1.f:.5f;
            Require(Place(scene,shape,{x,y,i<4?1.6f:-.6f},i!=Circle)!=nullptr,"Upload primitive");
        }
        history.Commit();
        history.Restore(false);
        Require(scene.GetObjects().empty(),"Undo blockout");
        history.Restore(true);
        Require(scene.GetObjects().size()==Count,"Redo blockout");
        const std::string path="smoke-blockout.Vanaheim";
        Require(io.Serialize(path,&scene) && io.Deserialize(path,&scene,&panel),"Blockout disk round trip");
        history.Bind(&scene);
        for(int i=0;i<Count;++i){
            auto* obj=scene.GetObjectByName(names[i]);
            Require(obj && obj->GetComponent<ModelComponent>() &&
                bool(Components::physicsBody.Find(*obj))==(i!=Circle),"Geometry or collider missing");
        }
        std::ofstream("smoke-ui05.txt")<<"Eight primitives, collider options, undo, redo and reload passed\n";
    }
    if(frame>=27 && frame<=29){
        auto* obj=scene.GetObjectByName(names[frame-27]);
        Require(obj!=nullptr,"Missing primitive selection");
        panel.SetHighlightedGameObject(obj);
        status="Selected "+obj->GetComponent<NameComponent>()->GetName();
    }
    if(frame==30){
        open=false;
        scene.AddCamera();
        auto* obj=scene.GetObjects().back();
        Require(CameraTools::Align(*obj,*eye),"Align camera");
        auto* t=obj->GetComponent<TransformComponent>();
        Require(t->GetPosition().z==view->GetPosition().z &&
            t->GetLocalRotationRadians().x==view->GetLocalRotationRadians().x,"Camera alignment mismatch");
        t->Translate(-1.6f,1.5f,-3.f);
        t->Rotate(12,26,0);
        history.Commit();
        CameraTools::Activate(scene,obj);
        history.Commit();
        history.Restore(false);
        Require(!CameraTools::Active(scene),"Undo active camera");
        history.Restore(true);
        Require(CameraTools::Active(scene)==obj,"Redo active camera");
        auto* copy=io.DuplicateBranch(scene,obj);
        Require(copy && !copy->GetComponent<CameraComponent>()->activeInGame,"Copied active camera");
        copy->hidden=true;
        const std::string path="smoke-camera.Vanaheim";
        panel.SetHighlightedGameObject(nullptr);
        Require(io.Serialize(path,&scene) && io.Deserialize(path,&scene,&panel),"Camera disk round trip");
        history.Bind(&scene);
        auto* active=CameraTools::Active(scene);
        Require(active && active->GetComponent<TransformComponent>()->GetPosition().z==-3.f,"Active camera lost");
        panel.SetHighlightedGameObject(active);
        view->Translate(0,4,-10);
        view->Rotate(20,0,0);
        eye->FixedUpdate(0.f);
    }
    if(frame>=30){
        auto* active=CameraTools::Active(scene);
        Require(active!=nullptr,"No active camera");
        auto* lens=active->GetComponent<CameraComponent>();
        lens->SetFOV(DirectX::XMConvertToRadians(35.f+float(frame-30)*10.f));
        Require(std::abs(lens->GetFOV_Degrees()-(35.f+float(frame-30)*10.f))<.01f,"FOV mismatch");
        Locator::GetGraphicsService()->gameView=frame==33;
    }
}catch(const std::exception& ex){
    std::ofstream("smoke-errors.txt",std::ios::app)<<"Blockout frame "<<frame<<" "<<ex.what()<<std::endl;
}
}
