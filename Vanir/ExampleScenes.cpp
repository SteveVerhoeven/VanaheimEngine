#include "VanirPCH.h"
#include "ExampleScenes.h"
#include "Blockout.h"
#include "CameraTools.h"
#include "EditorSession.h"
#include "Graphics.h"
#include "Vanir.h"
#include "ControlHelp.h"
#include <fstream>

namespace Examples {
namespace {
using DirectX::XMFLOAT3;
struct Template {
    const char* title;
    const char* exercise;
    const char* focus;
    XMFLOAT3 eye;
    float pitch;
};
const Template library[]={
    {"Courtyard","Move the cover with Snap on. Duplicate it to change the route through the gate.",
        "Low cover",{0,5,-12},19},
    {"Camera studio","Enable Game view to see the shot. Adjust the FOV, then choose Play to watch the sign spin.",
        "Studio camera",{0,3,-9},13},
    {"Gravity lab","Choose Play to drop the ball and capsule. Stop, change their heights and run it again.",
        "Drop ball",{0,3,-10},7}
};
constexpr int count=int(sizeof(library)/sizeof(library[0]));
int selected=0;
std::string status;

enum class ReleaseStatus { VerifiedTest, IsolatedReview, Planned };
struct ChangeNote { ReleaseStatus status; const char* title; const char* detail; const char* evidence; };
constexpr ChangeNote changes[]={
    {ReleaseStatus::VerifiedTest,"v0.9.9.7 Add Object follow-up","All creation menus expose Primitives and the three light types. Packaged Windows x64/x86 passed DX11 software-rendered smoke; this is not an engine main release.",
     "Engine test commit 36109d7 / GitHub Actions run 50777161779"},
    {ReleaseStatus::IsolatedReview,"Editor workflow and diagnostics","The asset workflow and scene diagnostics batches are under isolated review, not part of this shared test build.",
     "Engine draft pull requests #14 and #16"},
    {ReleaseStatus::Planned,"Production regression baseline","A repeatable hardware baseline and manual acceptance remain future verification, not a released capability.",
     "Physical GPU measurements and manual acceptance: not verified"}
};
const char* StatusLabel(ReleaseStatus value)
{
    switch(value){
    case ReleaseStatus::VerifiedTest: return "Released to test / verified";
    case ReleaseStatus::IsolatedReview: return "Isolated review / not released";
    case ReleaseStatus::Planned: return "Planned or pending verification";
    }
    return "Unknown";
}

bool changelogOpen=false;

void DrawDevelopmentChangelog(bool capture)
{
    bool shown[3]={};
    if(!changelogOpen && !capture)return;
    const auto* viewport=ImGui::GetMainViewport();
    ImGui::SetNextWindowPos({viewport->Pos.x+viewport->Size.x*.5f,viewport->Pos.y+70.f},
        capture?ImGuiCond_Always:ImGuiCond_Appearing,{.5f,0.f});
    ImGui::SetNextWindowSize({570,365},capture?ImGuiCond_Always:ImGuiCond_Appearing);
    const auto flags=ImGuiWindowFlags_NoSavedSettings|ImGuiWindowFlags_NoDocking|
        (capture?ImGuiWindowFlags_NoInputs|ImGuiWindowFlags_NoFocusOnAppearing:0);
    if(ImGui::Begin("Development changelog",capture?nullptr:&changelogOpen,flags)){
        ImGui::TextWrapped("Offline notes pinned to the tested build snapshot. This is not a live GitHub status.");
        for(unsigned i=0;i<sizeof(changes)/sizeof(changes[0]);++i){
            const auto& note=changes[i];
            ImGui::Separator();
            ImGui::TextUnformatted(StatusLabel(note.status));
            shown[i]=ImGui::IsItemVisible();
            ImGui::TextUnformatted(note.title);
            ImGui::TextWrapped("%s",note.detail);
            ImGui::TextWrapped("Evidence: %s",note.evidence);
        }
        const int frame=ImGui::GetFrameCount();
        if(capture && (frame==39 || frame==40) && shown[0] && shown[1] && shown[2])
            std::ofstream("smoke-session18-changelog.txt",std::ios::app)
                <<"VE-QOL-33 frame="<<frame<<" test=1 review=1 planned=1"<<std::endl;
        if(!capture && ImGui::Button("Close"))changelogOpen=false;
    }
    ImGui::End();
}

// Build a complete scene in a private resource manager. The current document
// and its mesh handles stay valid if generation or serialization fails.
struct Staging {
    ResourceManager* original=Locator::GetResourceManagerService();
    ResourceManager temporary;
    Staging(){Locator::ProvideResourceService(&temporary);}
    ~Staging(){Locator::ProvideResourceService(original);}
};
std::string Build(int index){
    using namespace Blockout;
    Staging staging;
    Scene scene;
    auto add=[&](Shape kind,const char* name,XMFLOAT3 at,XMFLOAT3 size,bool body=true){
        auto* obj=Place(scene,kind,at,body);
        if(!obj)throw std::runtime_error("Could not build example geometry.");
        obj->GetComponent<NameComponent>()->SetName(name);
        obj->GetComponent<TransformComponent>()->SetLocalScale(size);
        return obj;
    };
    add(Cube,"Foundation",{0,-.15f,1},{11,.3f,9});
    if(index==0){
        add(Cube,"Low cover",{-1,.5f,-1},{3,1,.65f});
        add(Cube,"East screen",{2.8f,1.1f,1},{.45f,2.2f,4});
        add(Cube,"West wing",{-3.2f,1.5f,4},{4.6f,3,1});
        add(Cube,"East wing",{3.2f,1.5f,4},{4.6f,3,1});
        add(Cube,"Lintel",{0,2.8f,4},{1.8f,.4f,1});
        add(Cylinder,"Tank",{-3.6f,1.2f,1.7f},{2,2.4f,2});
        add(Capsule,"Scale reference",{.3f,1,1.8f},{.8f,1,.8f});
    }else if(index==1){
        add(Cylinder,"Plinth",{0,.45f,1},{2.5f,.9f,2.5f});
        auto* sign=add(Cube,"Rotating sign",{0,1.75f,1},{2.1f,1.4f,.35f},false);
        if(!Components::spin.Add(*sign))throw std::runtime_error("Spin component unavailable.");
        add(Sphere,"Key marker",{-2,.7f,1},{1.4f,1.4f,1.4f});
        add(Cone,"Fill marker",{2,.9f,1},{1.6f,1.8f,1.6f});
        auto light=scene.GetLighting();
        light.lights[0].intensity=12;
        light.lights[0].position[0]=-2;
        scene.SetLighting(light);
        scene.AddCamera();
        auto* shot=scene.GetObjects().back();
        shot->GetComponent<NameComponent>()->SetName("Studio camera");
        shot->GetComponent<TransformComponent>()->Translate(-1.5f,2,-3);
        shot->GetComponent<TransformComponent>()->Rotate(10,20,0);
        shot->GetComponent<CameraComponent>()->SetFOV(DirectX::XMConvertToRadians(54.f));
        CameraTools::Activate(scene,shot);
    }else{
        auto* ball=add(Sphere,"Drop ball",{-1,3.8f,0},{1,1,1});
        auto* capsule=add(Capsule,"Drop capsule",{1.4f,3,0},{1,1,1});
        Components::physicsBody.Find(*ball)->settings.movable=true;
        Components::physicsBody.Find(*capsule)->settings.movable=true;
        add(Cube,"Step",{-1,.4f,0},{2,.8f,2});
        add(Cube,"Backstop",{0,.7f,3},{8,1.4f,.35f});
    }
    return SceneSerializer{}.Snapshot(scene);
}

bool Open(int index,bool prompt){
    auto& session=EditorSession::Get();
    if(prompt && !session.Confirm())return false;
    try{
        const auto bytes=Build(index);
        const auto& item=library[index];
        auto* scene=Locator::GetSceneManagerService()->GetActiveGameScene();
        auto* panel=Locator::GetEditorService()->GetUI<InspectorUI>();
        SceneSerializer io;
        if(!io.RestoreSnapshot(bytes,*scene))throw std::runtime_error(io.error);
        panel->RemoveObservers();
        panel->SetHighlightedGameObject(nullptr);
        session.NewDocument();
        panel->History().MarkRecovered();
        auto* eye=scene->GetSceneCamera();
        auto* t=eye->GetComponent<TransformComponent>();
        t->Translate(item.eye);
        t->Rotate(item.pitch,0,0);
        auto* lens=eye->GetComponent<CameraComponent>();
        lens->SetOrthoHeight(0);
        lens->SetFOV(DirectX::XM_PIDIV4);
        eye->FixedUpdate(0.f);
        Locator::GetGraphicsService()->gameView=false;
        panel->SetHighlightedGameObject(scene->GetObjectByName(item.focus));
        session.notice=status=std::string(item.title)+" opened as an unsaved copy.";
        return true;
    }catch(const std::exception& ex){
        status=std::string("Example failed: ")+ex.what();
        return false;
    }
}
}

void Draw(){
    const int frame=ImGui::GetFrameCount();
    const bool captureChangelog=ControlHelp::Smoke() && frame>=38 && frame<=41;
    if(!open){DrawDevelopmentChangelog(captureChangelog);return;}
    ImGui::SetNextWindowSize({320,320},ImGuiCond_FirstUseEver);
    if(ControlHelp::Smoke()){
        const auto pos=ImGui::GetMainViewport()->Pos;
        ImGui::SetNextWindowPos({pos.x+ImGui::GetMainViewport()->Size.x-226,pos.y+62});
        ImGui::SetNextWindowSize({220,344});
    }
    if(ImGui::Begin("Example Scenes",&open)){
        ImGui::TextDisabled("EDITABLE TEMPLATES");
        for(int i=0;i<count;++i)
            if(ImGui::Selectable(library[i].title,i==selected)){selected=i;status.clear();}
        ImGui::Separator();
        ImGui::TextWrapped("%s",library[selected].exercise);
        ImGui::Spacing();
        if(ImGui::Button("Open as copy",{-1,0}))Open(selected,true);
        if(ImGui::Button("Save current scene as...",{-1,0}) && EditorSession::Get().Save(true))
            status=EditorSession::Get().notice;
        ImGui::TextWrapped("%s",status.empty()?"Copies start untitled. Reopen a template to reset it.":status.c_str());
        if(ImGui::Button("Development changelog",{-1,0}))changelogOpen=true;
    }
    ImGui::End();
    DrawDevelopmentChangelog(captureChangelog);
}

void Smoke(int frame) try {
    if(frame<34 || frame>37)return;
    open=true;
    selected=(frame-34)%count;
    if(!Open(selected,false))throw std::runtime_error(status);
    auto* scene=Locator::GetSceneManagerService()->GetActiveGameScene();
    auto* panel=Locator::GetEditorService()->GetUI<InspectorUI>();
    auto* obj=scene->GetObjectByName(library[selected].focus);
    if(!obj || !panel->History().Dirty() || panel->GetHighlightedCameraGameobject()!=obj)
        throw std::runtime_error("Template did not open as an editable copy");
    if(frame==34){
        obj->GetComponent<NameComponent>()->SetName("Edited cover");
        if(!SceneSerializer{}.Serialize("smoke-example-copy.Vanaheim",scene))
            throw std::runtime_error("Example copy write failed");
    }
    if(frame==35 && (CameraTools::Active(*scene)!=obj || !scene->GetObjectByName("Rotating sign") ||
        !Components::spin.Find(*scene->GetObjectByName("Rotating sign"))))
        throw std::runtime_error("Studio camera or animation missing");
    if(frame==36 && (!Components::physicsBody.Find(*obj) || !Components::physicsBody.Find(*obj)->settings.movable))
        throw std::runtime_error("Movable body missing");
    if(frame==37){
        if(scene->GetObjectByName("Edited cover"))throw std::runtime_error("Template changed");
        Staging staging;
        Scene saved;
        if(!SceneSerializer{}.Deserialize("smoke-example-copy.Vanaheim",&saved,nullptr) ||
            !saved.GetObjectByName("Edited cover"))throw std::runtime_error("Copy did not retain edits");
        std::ofstream("smoke-ui07.txt")<<"Three templates, edited copy and pristine reopen passed"<<std::endl;
    }
}catch(const std::exception& ex){
    std::ofstream("smoke-errors.txt",std::ios::app)<<"Example frame "<<frame<<" "<<ex.what()<<std::endl;
}
}
