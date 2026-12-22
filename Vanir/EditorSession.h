#pragma once
#include <stdexcept>
#include "EditorHistory.h"
#include "RecoveryChain.h"
#include "SceneTabs.h"
#include "ControlHelp.h"
#include "RecoveryCourse.h"
#include "PlaySession.h"
#include "Blockout.h"
#include "ResourceManager.h"
#include <memory>
#include <cstdio>
#include "ComponentBrowser.h"
#include "EditorLayout.h"
#include "LayoutPreset.h"
#include "Shortcuts.h"
#include "Window.h"
#include "WindowsUtils.h"
#include <filesystem>
#include <algorithm>
#include <fstream>
#include <sstream>

// Document state is scoped to the current editor process. The portable build
// keeps its recovery ring alongside Vanir.exe and never writes autosaves over a scene.
class EditorSession final {
    InspectorUI* panel=nullptr;
    ViewportUI* viewport=nullptr;
    std::string file,dir="Recovery";
    ULONGLONG due=0;
    unsigned long long checkpoint=0,externalCheckpoint=0;
    int seconds=120,slots=5,nextSlot=0;
    bool enabled=true,started=false,ownsMarker=false;
    int accent=0;
    void ApplyAccent(){
        const ImVec4 palette[]={{.25f,.62f,1.f,1.f},{.13f,.81f,.68f,1.f},{1.f,.63f,.25f,1.f},{.71f,.55f,1.f,1.f}};
        auto col=palette[accent];
        auto* c=ImGui::GetStyle().Colors;
        c[ImGuiCol_SliderGrab]=c[ImGuiCol_CheckMark]=c[ImGuiCol_PlotLines]=c[ImGuiCol_TabHovered]=col;
        const ImVec4 deep{.045f+col.x*.35f,.07f+col.y*.35f,.09f+col.z*.4f,1};
        c[ImGuiCol_HeaderActive]=c[ImGuiCol_TabActive]=c[ImGuiCol_TabUnfocusedActive]=c[ImGuiCol_ButtonActive]=deep;
        c[ImGuiCol_HeaderHovered]=c[ImGuiCol_ButtonHovered]=c[ImGuiCol_FrameBgHovered]={.1f+.23f*col.x,.13f+.23f*col.y,.16f+.23f*col.z,1};
        c[ImGuiCol_DockingPreview]={col.x,col.y,col.z,.55f};
    }
    HANDLE lock=nullptr;
    Scene* probe=nullptr;
    Scene* Active(){return probe?probe:Locator::GetSceneManagerService()->GetActiveGameScene();}
    EditorHistory& History(){return panel->History();}
    static bool Smoke(){return GetEnvironmentVariableA("VANAHEIM_SMOKE",nullptr,0)!=0;}
    static bool Write(const std::string& path,const std::string& text){
        auto temp=path+".writing";
        std::ofstream out(temp,std::ios::binary|std::ios::trunc);
        out<<text;out.close();
        return out.good() && MoveFileExA(temp.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH);
    }
    std::string Slot(int n)const{return BackupRoot()+"Auto-"+std::to_string(n)+".Vanaheim";}
    RecoveryChain chain;
    RecoveryChain ReadChain() const {
        std::ifstream input(BackupRoot()+"pending");
        return RecoveryChain::Read(input);
    }
    int Pending() const {return ReadChain().Latest();}
    bool RecoverPending(){
        auto candidates=ReadChain();
        const int newest=candidates.Latest();
        if(!candidates.Restore([this](int slot){return Load(Slot(slot),true,true);})){
            notice="No valid checkpoint for this document. The current scene is unchanged. Check backups below.";
            settings=true;
            return false;
        }
        chain=candidates;
        ownsMarker=true;
        const int restored=chain.Latest();
        nextSlot=(restored+1)%slots;
        notice="Recovered "+Slot(restored)+" as an unsaved copy. Use Save As to keep it.";
        if(restored!=newest){
            notice="Could not open "+Slot(newest)+". "+notice;
            settings=true;
        }
        return true;
    }
    void Retire(){
        if(ownsMarker)DeleteFileA((BackupRoot()+"pending").c_str());
        ownsMarker=false;checkpoint=0;chain={};
    }
    void Schedule(){due=GetTickCount64()+1000ULL*seconds;}
    void Configure(SceneSerializer& serializer){
        if(Smoke())return;
        serializer.resolveMissing=[](const std::string& missing,bool texture){
            auto question="Missing asset\n"+missing+"\n\nChoose a replacement?";
            if(MessageBoxA(nullptr,question.c_str(),"Relink asset",MB_YESNO|MB_ICONWARNING)!=IDYES)return std::string{};
            return WindowsUtils::FileDialogs::OpenFile(texture?
                "Texture\0*.png;*.dds;*.bmp;*.jpg;*.tga\0":"Wavefront mesh\0*.obj\0");
        };
    }
    // The engine keeps a stable active Scene and camera. Each inactive slot
    // owns the document data it displaced, including GPU resources and undo.
    struct Tab {
        unsigned id=0;
        std::string path;
        ResourceManager assets;
        Scene document;
        Subject observers;
        InspectorUI::Ref selection{},pin{};
        std::vector<InspectorUI::Ref> others;
        EditorHistory edits;
        RecoveryChain backups;
        int cursor=0;
        bool marker=false;
        unsigned long long revision=0,external=0;
        DirectX::XMFLOAT3 position{};
        DirectX::XMFLOAT4 rotation{};
        float fov=0,ortho=0;
    };
    std::vector<std::unique_ptr<Tab>> tabs;
    size_t current=0;
    bool focusTab=true;
    std::string Prefix(unsigned id)const{
        return dir+(id?"/tab-"+std::to_string(id)+"-":"/");
    }
    std::string BackupRoot()const{return Prefix(tabs.empty()?0:tabs[current]->id);}
    unsigned FreeId()const{
        unsigned id=0;
        while(std::any_of(tabs.begin(),tabs.end(),[id](const auto& t){return t->id==id;}) ||
              GetFileAttributesA((Prefix(id)+"pending").c_str())!=INVALID_FILE_ATTRIBUTES)++id;
        return id;
    }
    static bool SamePath(const std::string& a,const std::string& b){
        if(a.empty() || b.empty())return false;
        std::error_code ec;
        if(std::filesystem::equivalent(a,b,ec))return true;
        auto left=std::filesystem::absolute(a,ec).lexically_normal();
        if(ec)return false;
        auto right=std::filesystem::absolute(b,ec).lexically_normal();
        return !ec && _wcsicmp(left.c_str(),right.c_str())==0;
    }
    const std::string& PathAt(size_t index)const{return index==current?file:tabs[index]->path;}
    std::string Title(size_t index)const{
        const auto& path=PathAt(index);
        return path.empty()?"Untitled "+std::to_string(tabs[index]->id+1):
            std::filesystem::path(path).filename().string();
    }
    void Exchange(Tab& slot){
        using std::swap;
        auto& world=*Active();
        auto& live=*Locator::GetResourceManagerService();
        auto& parked=slot.assets;
        // Icons and editor thumbnails live across documents. Keep them with
        // the global manager and move only scene textures into tab storage.
        std::vector<TextureData*> keep;
        keep.reserve(live.m_pTextures.size()+parked.m_pTextures.size());
        for(auto* tex:live.m_pTextures)if(tex->pTexture->GetIsEditorResource())keep.push_back(tex);
        keep.insert(keep.end(),parked.m_pTextures.begin(),parked.m_pTextures.end());
        live.m_pTextures.erase(std::remove_if(live.m_pTextures.begin(),live.m_pTextures.end(),
            [](auto* tex){return tex->pTexture->GetIsEditorResource();}),live.m_pTextures.end());
        parked.m_pTextures.swap(live.m_pTextures);
        live.m_pTextures.swap(keep);
        live.m_TextureFreeId=0;
        for(auto* tex:live.m_pTextures)tex->ID=live.m_TextureFreeId++;
        swap(live.m_p3DMeshes,parked.m_p3DMeshes);
        swap(live.m_p3DMaterials,parked.m_p3DMaterials);
        swap(live.m_MaterialFreeId,parked.m_MaterialFreeId);
        swap(live.m_MeshFreeId,parked.m_MeshFreeId);
        auto& other=slot.document;
        swap(world.m_Name,other.m_Name);
        swap(world.m_contents,other.m_contents);
        swap(world.m_Cleanup,other.m_Cleanup);
        swap(world.m_lighting,other.m_lighting);
        swap(world.m_shadowsEnabled,other.m_shadowsEnabled);
        swap(world.m_pGameObjects,other.m_pGameObjects);
        for(auto* obj:world.m_pGameObjects)obj->SetParentScene(&world);
        for(auto* obj:other.m_pGameObjects)obj->SetParentScene(&other);
        panel->SwapObservers(slot.observers);
        swap(panel->m_pGameObject,slot.selection.object);
        swap(panel->m_life,slot.selection.life);
        swap(panel->m_others,slot.others);
        swap(panel->m_pin,slot.pin);
        panel->m_reveal=true;
        swap(History(),slot.edits);
        swap(file,slot.path);
        swap(chain,slot.backups);
        swap(nextSlot,slot.cursor);
        swap(ownsMarker,slot.marker);
        swap(checkpoint,slot.revision);
        swap(externalCheckpoint,slot.external);
    }
    void SwitchTab(size_t index){
        focusTab=true;
        if(index==current || index>=tabs.size())return;
        auto& from=*tabs[current];
        auto& to=*tabs[index];
        auto& edits=History();
        edits.Bind(Active());
        edits.Commit();
        const int capacity=edits.limit;
        const bool visible=edits.show;
        auto clipboard=std::move(edits.clipboard);
        // A background document receives no Tick. Checkpoint pending edits
        // before leaving it, including rapid switches inside the timer window.
        if(enabled && !Smoke() && CanWrite() && edits.Dirty() &&
           (edits.RevisionId()!=checkpoint || edits.ExternalId()!=externalCheckpoint))Snapshot();
        auto* eye=Active()->GetSceneCamera();
        auto* transform=eye->GetComponent<TransformComponent>();
        auto* lens=eye->GetComponent<CameraComponent>();
        from.position=transform->GetPosition();
        from.rotation=transform->GetLocalRotationRadians();
        from.fov=lens->GetFOV_Radians();
        from.ortho=lens->OrthoHeight();
        Exchange(from);
        Exchange(to);
        current=index;
        if(to.fov>0){
            transform->Translate(to.position);
            transform->SetLocalRotation(to.rotation);
            lens->SetFOV(to.fov);
            lens->SetOrthoHeight(to.ortho);
            eye->FixedUpdate(0.f);
        }
        edits.limit=capacity;
        edits.show=visible;
        edits.clipboard=std::move(clipboard);
        edits.Bind(Active());
        edits.UpdateIsolation();
        Schedule();
    }
    void RemoveTab(size_t index){
        if(index==current)SwitchTab(index?index-1:1);
        auto& closed=*tabs[index];
        if(closed.marker)DeleteFileA((Prefix(closed.id)+"pending").c_str());
        tabs.erase(tabs.begin()+index);
        if(index<current)--current;
        focusTab=true;
    }
    int AskSave(){
        if(Smoke())return smokeAnswer;
        const auto question="Save changes to "+Title(current)+"?\nChoose Cancel to stay in the editor.";
        return MessageBoxA(Locator::GetWindowService()->GetWindowHandle(),question.c_str(),
            "Unsaved scene",MB_YESNOCANCEL|MB_ICONWARNING|MB_DEFBUTTON1);
    }
    int smokeAnswer=IDCANCEL;
    bool CloseTab(size_t index){
        const auto original=current;
        SwitchTab(index);
        const bool allowed=Confirm();
        if(index!=original)SwitchTab(original);
        if(!allowed)return false;
        if(tabs.size()==1)OpenTab();
        RemoveTab(index);
        return true;
    }
    void ResumeTabs(){
        // Recover each additional tab independently. Slot zero keeps the
        // original recovery filenames for compatibility with prior versions.
        WIN32_FIND_DATAA match{};
        HANDLE scan=FindFirstFileA((dir+"/tab-*-pending").c_str(),&match);
        if(scan==INVALID_HANDLE_VALUE)return;
        do{
            unsigned id=0;
            if(sscanf_s(match.cFileName,"tab-%u-pending",&id)!=1 || !id ||
               "tab-"+std::to_string(id)+"-pending"!=match.cFileName)continue;
            const auto marker=Prefix(id)+"pending";
            if(MessageBoxA(nullptr,"Recover another unclosed scene as an unsaved tab?",
                "Vanir recovery",MB_YESNO|MB_ICONQUESTION)!=IDYES){
                DeleteFileA(marker.c_str());
                continue;
            }
            const auto original=current;
            OpenTab();
            tabs[current]->id=id;
            if(!RecoverPending()){
                SwitchTab(original);
                RemoveTab(tabs.size()-1);
                settings=true;
            }
        }while(FindNextFileA(scan,&match));
        FindClose(scan);
    }
public:
    void SmokeTabs(int frame){
        static std::unique_ptr<PlaySession> thirdPersonProbe;
        if(Smoke() && frame==122 && thirdPersonProbe){
            thirdPersonProbe.reset();
            CloseTab(current);
        }
        if(!Smoke() || frame<110 || frame>120 || frame%2!=0)return;
        // Allow one full ImGui layout pass for each new tab before capture.
        frame=110+(frame-110)/2;
        auto& h=History();
        const auto example=dir+"/original.Vanaheim";
        auto check=[frame](bool ok,const char* name){
            std::ofstream(ok?"smoke-qol20.txt":"smoke-errors.txt",std::ios::app)
                <<"VE-QOL-20 "<<frame<<" "<<name<<" "<<ok<<std::endl;
        };
        if(frame==110){
            h.Commit();
            h.MarkSaved();
            Active()->AddGameObject(new GameObject("Tab A"));
            h.Commit();
            panel->SetHighlightedGameObject(Active()->GetObjectByName("Tab A"));
            check(h.Dirty() && Snapshot(),"first edits and checkpoint");
        }
        if(frame==111){
            check(OpenTab(example) && tabs.size()==2 && !h.Dirty() &&
                  Active()->GetObjectByName("Track") && !Active()->GetObjectByName("Tab A") &&
                  tabs.front()->edits.Dirty() && Pending()==-1,"separate document and recovery");
        }
        if(frame==112){
            Active()->AddGameObject(new GameObject("Tab B"));
            h.Commit();
            check(h.Dirty() && Snapshot() && OpenTab(example) && tabs.size()==2 &&
                  Active()->GetObjectByName("Tab B"),"duplicate open keeps unsaved changes");
            check(!CloseTab(0) && current==1 && tabs.size()==2,"cancel background close");
        }
        if(frame==113){
            SwitchTab(0);
            check(h.Dirty() && Pending()>=0 && Active()->GetObjectByName("Tab A") &&
                  !Active()->GetObjectByName("Tab B") &&
                  panel->GetHighlightedCameraGameobject()==Active()->GetObjectByName("Tab A"),
                  "restore first scene and selection");
            h.Restore(false);
            check(!h.Dirty() && !Active()->GetObjectByName("Tab A"),"independent undo");
        }
        if(frame==114){
            check(!OpenTab(dir+"/broken.Vanaheim") && current==0 && tabs.size()==2 &&
                  !h.Dirty(),"failed open preserves active scene");
            check(!Confirm(true) && current==0 && tabs.size()==2,"cancel exit");
            SwitchTab(1);
            check(h.Dirty() && Active()->GetObjectByName("Tab B") && Pending()>=0,
                  "second document retained");
        }
        if(frame==115){
            check(Save() && !h.Dirty() && Pending()==-1,"save active document only");
            Active()->AddGameObject(new GameObject("Discard this"));
            h.Commit();
            smokeAnswer=IDNO;
            check(CloseTab(current) && tabs.size()==1 && current==0 && !h.Dirty() &&
                  !Active()->GetObjectByName("Tab B"),"discard only selected scene");
            smokeAnswer=IDCANCEL;
            check(OpenTab(example) && Active()->GetObjectByName("Tab B") &&
                  !Active()->GetObjectByName("Discard this") && !h.Dirty(),"saved scene reload");
            if(tabs.size()==2)CloseTab(current);
            const auto prior=current, count=tabs.size();
            const auto fixture=dir+"/session17-lighting-fixture.Vanaheim";
            bool empty=OpenStarter(Starter::Empty) && tabs.size()==count+1 &&
                !Active()->GetObjectByName("Showcase anchor");
            if(tabs.size()>count)CloseTab(current);
            const bool first=OpenStarter(Starter::FirstPerson) && tabs.size()==count+1 &&
                Active()->GetObjectByName("Course player") &&
                Components::controller.Find(*Active()->GetObjectByName("Course player")) &&
                Active()->GetObjectByName("Course deck") && h.Dirty();
            if(tabs.size()>count){smokeAnswer=IDNO;CloseTab(current);smokeAnswer=IDCANCEL;}
            bool lighting=OpenStarter(Starter::Lighting) && tabs.size()==count+1 &&
                Active()->GetObjectByName("Template camera") &&
                Active()->GetObjectByName("Showcase anchor") && h.Dirty();
            bool reopened=false;
            if(lighting && !std::filesystem::exists(fixture)){
                file=fixture;
                if(Save() && CloseTab(current) && OpenTab(fixture)){
                    reopened=Active()->GetObjectByName("Template camera") &&
                        Active()->GetObjectByName("Showcase anchor") && !h.Dirty();
                }
                if(tabs.size()>count){smokeAnswer=IDNO;CloseTab(current);smokeAnswer=IDCANCEL;}
                DeleteFileA(fixture.c_str());
            }
            const bool valid=empty && first && lighting && reopened && current==prior && tabs.size()==count;
            std::ofstream(valid?"smoke-session17-template.txt":"smoke-errors.txt",std::ios::app)
                <<"VE-QOL-32 empty="<<empty<<" lighting="<<lighting<<" reopen="<<reopened
                <<" independent="<<(current==prior && tabs.size()==count)<<" firstPerson="<<first<<std::endl;
            try{
                if(!OpenStarter(Starter::ThirdPerson))throw std::runtime_error("third-person starter did not open");
                const auto path=dir+"/session19-third-person.Vanaheim";
                if(std::filesystem::exists(path))throw std::runtime_error("third-person smoke path already exists");
                file=path;
                if(!Save() || !CloseTab(current) || !OpenTab(path))throw std::runtime_error("third-person save/reopen failed");
                DeleteFileA(path.c_str());
                auto* savedPlayer=Active()->GetObjectByName("Third-person player");
                auto* savedAvatar=Active()->GetObjectByName("Player avatar");
                if(!savedPlayer || !savedAvatar || savedAvatar->Parent()!=savedPlayer ||
                    !Components::controller.Find(*savedPlayer) || !Components::controller.Find(*savedPlayer)->thirdPerson)
                    throw std::runtime_error("third-person scene settings were not restored");
                auto play=PlaySession::Start(SceneSerializer{}.Snapshot(*Active()),*Active()->GetSceneCamera());
                auto* motor=play->Bodies().Player();
                auto* avatar=play->World().GetObjectByName("Player avatar");
                if(!motor || !avatar || !avatar->Parent())throw std::runtime_error("third-person avatar is missing in Play");
                auto& sim=play->Bodies().Simulation();
                auto* eye=play->World().GetSceneCamera()->GetComponent<TransformComponent>();
                const float start=sim.GetPose(motor->Body()).position.z;
                const float cameraStart=eye->GetPosition().z;
                play->input.forward=1.f;
                for(int i=0;i<45;++i)play->Advance(1.f/60.f);
                const auto final=sim.GetPose(motor->Body()).position;
                const auto camera=eye->GetPosition();
                if(final.z-start<1.f || std::abs((camera.z-cameraStart)-(final.z-start))>.02f ||
                    final.z-camera.z<3.f || camera.y-final.y<1.f ||
                    std::abs(avatar->Parent()->GetComponent<TransformComponent>()->GetPosition().z-final.z)>.02f)
                    throw std::runtime_error("third-person camera did not follow the moving avatar");
                std::ofstream("smoke-session19-third-person.txt")<<"saveReopen=1 visibleAvatar=1 move=1 follow=1 captureFrame=121"<<std::endl;
                thirdPersonProbe=std::move(play);
            }catch(const std::exception& e){
                std::ofstream("smoke-errors.txt",std::ios::app)<<"Session 19: "<<e.what()<<std::endl;
                if(tabs.size()>count){smokeAnswer=IDNO;CloseTab(current);smokeAnswer=IDCANCEL;}
            }

        }
    }
    template<class Visit> void VisitInactive(Visit visit){
        for(size_t i=0;i<tabs.size();++i)if(i!=current)
            visit(tabs[i]->document,tabs[i]->edits);
    }
    void ReleaseTabs(){tabs.clear();}
    bool OpenTab(const std::string& path={}){
        if(!path.empty())for(size_t i=0;i<tabs.size();++i)
            if(SamePath(PathAt(i),path)){SwitchTab(i);return true;}
        auto added=std::make_unique<Tab>();
        added->id=FreeId();
        auto original=current;
        tabs.push_back(std::move(added));
        SwitchTab(tabs.size()-1);
        if(!path.empty() && !Load(path,false,Smoke())){
            SwitchTab(original);
            tabs.pop_back();
            return false;
        }
        if(path.empty())NewDocument();
        return true;
    }
    enum class Starter { Empty, FirstPerson, ThirdPerson, Lighting };
    bool OpenStarter(Starter starter){
        const auto original=current;
        if(!OpenTab())return false;
        auto& scene=*Active();
        try{
            if(starter==Starter::ThirdPerson){
                PlaceCourseBlock(scene,{0.f,0.f,0.f},"Movement platform",
                    {0.f,-.18f,4.f},{14.f,.36f,20.f},{.19f,.28f,.33f});
                auto player=std::make_unique<GameObject>("Third-person player");
                player->GetComponent<TransformComponent>()->SetLocalPosition({0.f,1.f,0.f});
                auto* controller=Components::controller.Attach(*player,false);
                if(!controller)throw std::runtime_error("Player controller unavailable.");
                controller->thirdPerson=true;
                auto* actor=player.get();
                scene.AddGameObject(actor);
                player.release();
                auto* avatar=PlaceCourseBlock(scene,{0.f,0.f,0.f},"Player avatar",
                    {0.f,.85f,0.f},{.65f,1.3f,.6f},{.92f,.38f,.08f});
                Components::physicsBody.Remove(*avatar);
                if(!History().Attach({avatar},actor))throw std::runtime_error("Could not attach the visible player avatar.");
                History().Commit();
                panel->SetHighlightedGameObject(actor);
            }else if(starter==Starter::FirstPerson){
                auto* player=AddRecoveryCourse(scene,{0.f,0.f,0.f});
                if(!player || !Components::controller.Find(*player))
                    throw std::runtime_error("Could not create the first-person starter.");
                History().Commit();
                panel->SetHighlightedGameObject(player);
            }else if(starter==Starter::Lighting){
                const auto before=scene.GetObjects().size();
                scene.AddCamera();
                if(scene.GetObjects().size()!=before+1)
                    throw std::runtime_error("Could not create the starter camera.");
                auto* camera=scene.GetObjects().back();
                camera->GetComponent<NameComponent>()->SetName("Template camera");
                camera->GetComponent<TransformComponent>()->SetLocalPosition({0.f,3.f,-8.f});
                if(!scene.AddLight(Components::Kind::Point,{0.f,4.f,-2.f}))
                    throw std::runtime_error("Could not create the starter light.");
                PlaceCourseBlock(scene,{0.f,0.f,0.f},"Showcase deck",{0.f,-.2f,0.f},{8.f,.4f,8.f},{.20f,.23f,.27f});
                PlaceCourseBlock(scene,{0.f,0.f,0.f},"Showcase anchor",{0.f,.75f,0.f},{1.5f,1.5f,1.5f},{.58f,.36f,.20f});
                History().Commit();
            }
            notice=starter==Starter::Lighting?"Lighting showcase created in a new tab. Use Save As to keep it.":starter==Starter::FirstPerson?"First-person course created in a new tab. Press Play to try it.":starter==Starter::ThirdPerson?"Third-person course created in a new tab. Press Play to move the visible avatar.":"Empty starter opened in a new tab.";
            return true;
        }catch(const std::exception& e){
            RemoveTab(current);
            if(current!=original)SwitchTab(original);
            notice=e.what();
            return false;
        }
    }
    void CloseCurrentTab(){CloseTab(current);}
    void DrawTabs(){
        const bool captureTemplates=ControlHelp::Smoke() && ImGui::GetFrameCount()==119;
        if(ImGui::SmallButton("New from template") || captureTemplates)ImGui::OpenPopup("Vanir starter templates");
        if(ImGui::BeginPopup("Vanir starter templates")){
            if(ImGui::MenuItem("Empty scene"))OpenStarter(Starter::Empty);
            if(ImGui::MenuItem("First-person course"))OpenStarter(Starter::FirstPerson);
            if(ImGui::MenuItem("Third-person movement"))OpenStarter(Starter::ThirdPerson);
            if(ImGui::MenuItem("Lighting showcase"))OpenStarter(Starter::Lighting);
            if(ControlHelp::Smoke() && ImGui::GetFrameCount()==120)ImGui::CloseCurrentPopup();
            ImGui::EndPopup();
        }
        std::vector<SceneTabs::Label> labels;
        for(size_t i=0;i<tabs.size();++i)
            labels.push_back({tabs[i]->id,Title(i),PathAt(i),i==current?History().Dirty():tabs[i]->edits.Dirty()});
        const auto action=SceneTabs::Draw(labels,static_cast<int>(current),focusTab);
        focusTab=false;
        if(action.close>=0)CloseTab(static_cast<size_t>(action.close));
        else if(action.create)OpenTab();
        else if(action.select>=0)SwitchTab(static_cast<size_t>(action.select));
    }
    bool CanWrite() const {return lock && lock!=INVALID_HANDLE_VALUE;}
    bool Ready() const {return started;}
    bool settings=false;
    std::string notice;
    ~EditorSession(){if(lock && lock!=INVALID_HANDLE_VALUE)CloseHandle(lock);}
    static EditorSession& Get(){static EditorSession state;return state;}
    bool Load(const std::string& path,bool recovery=false,bool quiet=false){
        SceneSerializer serializer;
        Configure(serializer);
        if(!serializer.Deserialize(path,Active(),panel)){
            notice="Could not open "+path+"\n"+serializer.error;
            if(!quiet && !Smoke())MessageBoxA(nullptr,notice.c_str(),"Vanir kept the current scene",MB_OK|MB_ICONERROR);
            return false;
        }
        panel->SetHighlightedGameObject(nullptr);
        History().Bind(Active());
        if(!recovery)Retire();
        else chain={};
        file=recovery?"":path;
        if(recovery || !serializer.replacements.empty())History().MarkRecovered();
        notice=recovery?"Recovered a snapshot. Save As to keep this version.":"Opened "+path;
        Schedule();return true;
    }
    bool Save(bool as=false){
        auto& h=History();h.Bind(Active());h.Commit();
        auto path=file;
        if(Smoke() && (path.empty() || as))return false;
        if(path.empty() || as)path=WindowsUtils::FileDialogs::SaveFile("Vanaheim Scene (*.Vanaheim)\0*.Vanaheim\0");
        if(path.empty())return false;
        for(size_t i=0;i<tabs.size();++i)if(i!=current && SamePath(PathAt(i),path)){
            notice="This file is open in another tab. Choose a different name.";
            if(!Smoke())MessageBoxA(nullptr,notice.c_str(),"Save As",MB_OK|MB_ICONWARNING);
            return false;
        }
        if(!SceneSerializer{}.Serialize(path,Active())){
            if(!Smoke())MessageBoxA(nullptr,"Save failed. Check free space, write access and scene data.","Vanir",MB_OK|MB_ICONERROR);
            return false;
        }
        file=path;h.MarkSaved();Retire();notice="Saved "+path;Schedule();return true;
    }
    bool Confirm(bool closing=false){
        auto& h=History();h.Bind(Active());h.Commit();
        if(closing){
            const auto original=current;
            for(size_t i=0;i<tabs.size();++i){
                if(!(i==current?h.Dirty():tabs[i]->edits.Dirty()))continue;
                SwitchTab(i);
                if(!Confirm()){SwitchTab(original);return false;}
            }
            SwitchTab(original);
            if(CanWrite() && !Smoke())Write(dir+"/active-scene",file);
            for(const auto& item:tabs)if(item->marker)
                DeleteFileA((Prefix(item->id)+"pending").c_str());
            Preferences();
            Retire();
            return true;
        }
        if(!h.Dirty())return true;
        const int answer=AskSave();
        return answer==IDNO || (answer==IDYES && Save());
    }
    void NewDocument(){
        Retire();file.clear();notice.clear();History().Bind(Active());Schedule();
    }
    bool Snapshot(){
        if(!lock || lock==INVALID_HANDLE_VALUE)return false;
        auto& h=History();h.Bind(Active());h.Commit();
        const int n=chain.Target(nextSlot,slots);
        if(SamePath(file,Slot(n)) || std::any_of(tabs.begin(),tabs.end(),
            [&](const auto& tab){return SamePath(tab->path,Slot(n));})){
            notice="The next backup is the open scene. Save As outside Recovery first.";
            settings=true;
            return false;
        }
        auto updated=chain;
        updated.Publish(n,slots);
        if(!SceneSerializer{}.Serialize(Slot(n),Active()) || !Write(BackupRoot()+"pending",updated.Encode())){
            notice="Autosave failed. Check the recovery folder.";settings=true;return false;
        }
        chain=updated;ownsMarker=true;nextSlot=(n+1)%slots;
        Write(BackupRoot()+"next",std::to_string(nextSlot));
        checkpoint=h.RevisionId();externalCheckpoint=h.ExternalId();notice="Autosaved "+Slot(n);Schedule();return true;
    }
    bool layoutWindow=false;
    int pendingLayout=-1;
    std::string layoutStatus;
    static constexpr int layoutCount=6;
    std::string LayoutPath(int slot)const{return dir+"/workspace-"+std::to_string(slot);}
    bool ReadLayout(int slot,LayoutPreset& preset)const{
        if(slot<0 || slot>=layoutCount)return false;
        std::ifstream layoutFile(LayoutPath(slot),std::ios::binary);
        return layoutFile && preset.Read(layoutFile);
    }
    bool SaveLayout(int slot,const std::string& name){
        if(!CanWrite() || slot<0 || slot>=layoutCount || !LayoutPreset::ValidName(name))return false;
        size_t size=0;
        const char* ini=ImGui::SaveIniSettingsToMemory(&size);
        LayoutPreset preset{name,editorLayout,std::string(ini,size)};
        const auto data=preset.Encode();
        std::istringstream check(data);
        return preset.Read(check) && Write(LayoutPath(slot),data);
    }
    // Docking nodes must be replaced between frames, outside all Begin/End pairs.
    bool ApplyPendingLayout(){
        if(pendingLayout<0)return false;
        LayoutPreset preset;
        const bool ok=ReadLayout(pendingLayout,preset);
        pendingLayout=-1;
        ImGui::ClearIniSettings();
        editorLayout=ok?preset.panels:EditorLayout{};
        if(ok)ImGui::LoadIniSettingsFromMemory(preset.docking.data(),preset.docking.size());
        ImGui::MarkIniSettingsDirty();
        layoutStatus=ok?"Loaded "+preset.name:"Invalid layout. Restored defaults.";
        return true;
    }
    void DrawLayouts(){
        if(!layoutWindow)return;
        static int selected=0;
        static char name[48]{};
        ImGui::SetNextWindowSize({332,310},ImGuiCond_FirstUseEver);
        if(ImGui::Begin("Saved layouts",&layoutWindow,ImGuiWindowFlags_NoSavedSettings)){
            static std::string titles[layoutCount];
            static bool existsOnDisk[layoutCount]{};
            static bool refresh=true;
            if(refresh || ImGui::IsWindowAppearing() || Smoke()){
                for(int i=0;i<layoutCount;++i){
                    LayoutPreset item;
                    existsOnDisk[i]=GetFileAttributesA(LayoutPath(i).c_str())!=INVALID_FILE_ATTRIBUTES;
                    titles[i]=ReadLayout(i,item)?item.name:"";
                }
                refresh=false;
            }
            for(int i=0;i<layoutCount;++i){
                ImGui::PushID(i);
                const auto label=std::to_string(i+1)+"   "+(!titles[i].empty()?titles[i]:
                    existsOnDisk[i]?"Invalid":"Empty");
                if(ImGui::Selectable(label.c_str(),selected==i)){
                    selected=i;
                    strncpy_s(name,sizeof(name),titles[i].c_str(),_TRUNCATE);
                    layoutStatus.clear();
                }
                ImGui::PopID();
            }
            ImGui::Separator();
            ImGui::SetNextItemWidth(-1);
            ImGui::InputTextWithHint("##name","Layout name",name,sizeof(name));
            const bool exists=existsOnDisk[selected];
            ImGui::BeginDisabled(!CanWrite() || !LayoutPreset::ValidName(name));
            if(ImGui::Button(exists?"Replace selected":"Save current")){
                layoutStatus=SaveLayout(selected,name)?"Saved "+std::string(name):"Save failed.";
                refresh=true;
            }
            ImGui::EndDisabled();
            ImGui::SameLine();
            ImGui::BeginDisabled(!exists);
            if(ImGui::Button("Load"))pendingLayout=selected;
            ImGui::EndDisabled();
            if(!layoutStatus.empty())ImGui::TextWrapped("%s",layoutStatus.c_str());
        }
        ImGui::End();
    }
    bool SaveKeys(const Shortcuts::Map& keys){
        std::ostringstream data;
        keys.Write(data);
        return CanWrite() && Write(dir+"/shortcuts",data.str());
    }
    bool ReadKeys(Shortcuts::Map& keys){
        std::ifstream in(dir+"/shortcuts");
        return in && keys.Read(in);
    }
    void BindViewport(ViewportUI* ui){viewport=ui;}
    void Start(InspectorUI* ui,bool initialize=true){
        panel=ui;
        if(!initialize || started || !Active())return;
        started=true;
        tabs.push_back(std::make_unique<Tab>());
        History().Bind(Active());
        if(Smoke())dir="SmokeRecovery-"+std::to_string(GetCurrentProcessId())+"-"+std::to_string(GetTickCount64());
        CreateDirectoryA(dir.c_str(),nullptr);
        lock=CreateFileA((dir+"/session.lock").c_str(),GENERIC_WRITE,0,nullptr,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
        if(lock==INVALID_HANDLE_VALUE){
            enabled=false;notice="Recovery disabled. Folder unavailable or in use by another editor.";settings=true;return;
        }
        if(std::filesystem::exists(dir+"/shortcuts") && !ReadKeys(Shortcuts::bindings))
            Shortcuts::message="Invalid shortcut settings. Using defaults.";
        int interval=120,count=5,capacity=64,automatic=1;
        std::ifstream preferences(dir+"/preferences");
        if(preferences>>interval>>count>>capacity>>automatic){
            int choice=0;
            if(preferences>>choice){
                accent=std::clamp(choice,0,3);
                if(viewport){
                    viewport->ReadPreferences(preferences);
                    editorLayout.Read(preferences);
                }
            }
            seconds=std::clamp(interval,15,1800);slots=std::clamp(count,2,12);
            History().limit=std::clamp(capacity,4,256);enabled=automatic!=0;
        }
        ApplyAccent();
        int n=0;
        if(std::ifstream(BackupRoot()+"next")>>n && n>=0 && n<slots)nextSlot=n;
        Schedule();
        n=Pending();
        if(!Smoke() && n<0){
            std::ifstream previous(dir+"/active-scene",std::ios::binary);
            std::string last;
            if(std::getline(previous,last) && !last.empty() && last.size()<32768 &&
               !Load(last,false,true))settings=true;
        }
        if(n>=0 && !Smoke()){
            const auto response=MessageBoxA(nullptr,"An unclosed autosave was found. Open it as an unsaved scene?\nBackups are also available under Recovery.",
                "Vanir recovery",MB_YESNO|MB_ICONQUESTION);
            if(response==IDYES)RecoverPending();
            else DeleteFileA((BackupRoot()+"pending").c_str());
        }else if(n<0 && !Smoke() && GetFileAttributesA((BackupRoot()+"pending").c_str())!=INVALID_FILE_ATTRIBUTES){
            notice="Unreadable recovery marker. Choose a backup below to open an unsaved copy.";
            settings=true;
        }
        if(!Smoke())ResumeTabs();
    }
    void Tick(){
        if(Smoke() && !probe)return;
        auto& h=History();
        if(!h.Dirty() && ownsMarker && checkpoint!=0)Retire();
        if(enabled && GetTickCount64()>=due && !ImGui::IsAnyItemActive() && !ImGui::IsMouseDown(0)){
            Schedule();
            h.Commit();
            if(h.Dirty() && (h.RevisionId()!=checkpoint || h.ExternalId()!=externalCheckpoint))Snapshot();
        }
    }
    void Preferences(){
        if(!CanWrite())return;
        std::ostringstream values;
        values<<seconds<<' '<<slots<<' '<<History().limit<<' '<<int(enabled)<<' '<<accent;
        if(viewport){
            values<<'\n';
            viewport->WritePreferences(values);
            values<<'\n';
            editorLayout.Write(values);
        }
        if(!Write(dir+"/preferences",values.str())){
            notice="Could not save preferences. Check the recovery folder.";
            settings=true;
        }
    }
    void Draw(){
        if(!settings)return;
        ImGui::SetNextWindowSize({410,370},ImGuiCond_FirstUseEver);
        if(ImGui::Begin("Recovery and preferences",&settings)){
            ImGui::TextWrapped("%s",file.empty()?"Untitled scene":file.c_str());
            ImGui::Separator();
            ImGui::BeginDisabled(lock==INVALID_HANDLE_VALUE);
            if(ImGui::Combo("Accent",&accent,"Fjord\0Spruce\0Amber\0Heather\0")){ApplyAccent();Preferences();}
            ImGui::TextDisabled("%s   Commands     %s   Maximize viewport",Shortcuts::Key(Shortcuts::Palette),Shortcuts::Key(Shortcuts::Maximize));
            ImGui::Separator();
            bool edited=ImGui::Checkbox("Autosave",&enabled);
            edited|=ImGui::SliderInt("Seconds",&seconds,15,1800,"%d",ImGuiSliderFlags_AlwaysClamp);
            edited|=ImGui::SliderInt("Backup slots",&slots,2,12,"%d",ImGuiSliderFlags_AlwaysClamp);
            if(edited){Schedule();Preferences();}
            if(ImGui::Button("Save snapshot now"))Snapshot();
            ImGui::EndDisabled();
            ImGui::TextWrapped("%s",notice.c_str());
            ImGui::Separator();ImGui::TextDisabled("OPEN AS UNSAVED COPY");
            for(int i=0;i<12;i++){
                WIN32_FILE_ATTRIBUTE_DATA attr{};
                auto path=Slot(i);
                if(!GetFileAttributesExA(path.c_str(),GetFileExInfoStandard,&attr))continue;
                FILETIME local{};SYSTEMTIME time{};
                FileTimeToLocalFileTime(&attr.ftLastWriteTime,&local);
                FileTimeToSystemTime(&local,&time);
                char label[96]{};
                sprintf_s(label,"Backup %02d    %04u-%02u-%02u   %02u:%02u:%02u",i,
                    unsigned(time.wYear),unsigned(time.wMonth),unsigned(time.wDay),unsigned(time.wHour),unsigned(time.wMinute),unsigned(time.wSecond));
                if(ImGui::Selectable(label) && Confirm() && Load(path,true)){
                    chain.Publish(i,slots);
                    Snapshot();
                }
            }
        }
        ImGui::End();
    }
    bool InterruptWriter() const {
        if(!Smoke() || !GetEnvironmentVariableA("GITHUB_ACTIONS",nullptr,0))return true;
        wchar_t exe[MAX_PATH]{};
        const auto count=GetModuleFileNameW(nullptr,exe,MAX_PATH);
        if(!count || count>=MAX_PATH)return false;
        auto cmd=L"\""+std::wstring(exe)+L"\" --interrupt-recovery-probe";
        const auto cwd=std::filesystem::absolute(dir);
        STARTUPINFOW startup{};startup.cb=sizeof(startup);
        PROCESS_INFORMATION proc{};
        if(!CreateProcessW(exe,cmd.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,cwd.c_str(),&startup,&proc))return false;
        CloseHandle(proc.hThread);
        DWORD code=0;
        if(WaitForSingleObject(proc.hProcess,10000)==WAIT_OBJECT_0)GetExitCodeProcess(proc.hProcess,&code);
        else TerminateProcess(proc.hProcess,83);
        CloseHandle(proc.hProcess);
        if(code!=81)return false;
        std::ofstream("smoke-interruption.txt")<<"Writer exit 81 after flush. Verifying previous checkpoint."<<std::endl;
        return true;
    }
    bool TestViewportPreferences(){
        if(!Smoke() || !viewport || !CanWrite())return false;
        std::ostringstream original;
        viewport->WritePreferences(original);
        auto apply=[this](const std::string& text){
            std::istringstream input(text);
            viewport->ReadPreferences(input);
        };
        auto currentPreferences=[this](){
            std::ostringstream output;
            viewport->WritePreferences(output);
            return output.str();
        };
        const std::string example="viewport1 1 1 2 45 0.25 3";
        apply(example);
        const auto initialLayout=editorLayout;
        editorLayout.assets=2;
        editorLayout.transform=false;
        editorLayout.panels=37;
        Preferences();
        apply(original.str());
        std::ifstream saved(dir+"/preferences");
        int interval,count,capacity,automatic,choice;
        bool valid=bool(saved>>interval>>count>>capacity>>automatic>>choice);
        viewport->ReadPreferences(saved);
        EditorLayout restored;
        const bool layoutOK=restored.Read(saved) && restored.assets==2 && !restored.transform &&
            restored.panels==37 && restored.viewTools;
        editorLayout=initialLayout;
        std::ofstream(layoutOK?"smoke-ui02.txt":"smoke-errors.txt",std::ios::app)
            <<"Layout preferences round trip: "<<layoutOK<<std::endl;
        valid=valid && currentPreferences()==example;
        apply("");
        apply("viewport1 0 0 1");
        valid=valid && currentPreferences()==example;
        apply(original.str());
        return valid && currentPreferences()==original.str();
    }
    bool TestBrowser(){
        const auto& catalog=ComponentBrowser::Catalog();
        auto find=[&](const char* text){
            return std::find_if(catalog.begin(),catalog.end(),[&](const auto& entry){return entry.Matches(text);});
        };
        auto custom=find("CuStOm character");
        if(custom==catalog.end() || std::string_view(custom->key)!="custom.character" ||
           find("lighting spot")==catalog.end() || find("playerHealth")==catalog.end() ||
           find("missing-entry-999")!=catalog.end() ||
           catalog.size()!=std::size(Components::registry)+std::tuple_size_v<decltype(Components::schemas)>)return false;
        Scene sample;
        auto* actor=new GameObject("Actor");
        auto* locked=new GameObject("Locked");
        locked->locked=true;
        sample.AddGameObject(actor);
        sample.AddGameObject(locked);
        EditorHistory edits;
        edits.Bind(&sample);
        const auto& schema=Custom::CharacterBehaviour::schema;
        if(!custom->Attach({actor,locked}) || schema.Find(*locked) || custom->Attach({actor}) ||
           schema.fields[1].Edit(*actor,21) || !schema.fields[1].Edit(*actor,4))return false;
        edits.Commit();
        edits.Restore(false);
        if(schema.Find(*actor))return false;
        edits.Restore(true);
        if(!schema.Find(*actor) || schema.Find(*actor)->speed!=4)return false;
        SceneSerializer io;
        const auto bytes=io.Snapshot(sample);
        Scene loaded;
        if(!io.RestoreSnapshot(bytes,loaded))return false;
        auto* clone=loaded.GetObjectByName("Actor");
        if(!clone || !schema.Find(*clone) || schema.Find(*clone)->speed!=4)return false;
        clone->RuntimeUpdate(.5f);
        if(clone->GetComponent<TransformComponent>()->GetPosition().z!=2)return false;
        auto corrupt=bytes;
        const auto offset=corrupt.find("speed: 4");
        if(offset==std::string::npos)return false;
        corrupt.replace(offset,8,"speed: 999");
        return !io.RestoreSnapshot(corrupt,loaded) && loaded.GetObjectByName("Actor")==clone;
    }
    bool TestRegisteredComponents(){
        // Called only inside TestRecovery's isolated resource manager.
        Scene sample;
        auto* obj=new GameObject("Rotor");
        sample.AddGameObject(obj);
        EditorHistory h;
        h.Bind(&sample);
        const auto& schema=Components::spin;
        const auto& enabledField=schema.fields[0];
        const auto& speed=schema.fields[1];
        if(!schema.Add(*obj) || schema.Add(*obj) || speed.Edit(*obj,721) ||
            !speed.Edit(*obj,-90) || !enabledField.Edit(*obj,0))return false;
        obj->locked=true;
        if(schema.Remove(*obj) || speed.Edit(*obj,0))return false;
        obj->locked=false;
        if(!Components::Add(*obj,Components::Kind::Camera) ||
           !Components::Add(*obj,Components::Kind::Spot) ||
           !Components::lens[1].Edit(*obj,.25f) || Components::lens[2].Edit(*obj,.2f) ||
           !Components::illumination[1].Edit(*obj,33))return false;
        h.Commit();
        if(!schema.Remove(*obj))return false;
        h.Commit();h.Restore(false);
        auto matches=[&](GameObject* item){
            if(!item)return false;
            auto* spin=schema.Find(*item);
            auto* camera=item->GetComponent<CameraComponent>();
            auto* lamp=item->GetComponent<LightComponent>();
            return spin && spin->GetParentObject()==item && !spin->enabled &&
                spin->degreesPerSecond==-90 && camera && camera->GetNear()==.25f && lamp && lamp->data.power==33;
        };
        if(!matches(obj))return false;
        h.Restore(true);
        if(schema.Find(*obj))return false;
        h.Restore(false);
        if(!matches(obj))return false;
        SceneSerializer io;
        auto* copy=io.DuplicateBranch(sample,obj);
        if(!matches(copy) || !speed.Edit(*copy,2) || !matches(obj))return false;
        if(!Components::Assign(schema,*schema.Find(*copy),Components::Capture(schema,*schema.Find(*obj))) ||
            !matches(copy))return false;
        const auto path=dir+"/registered.Vanaheim";
        if(!io.Serialize(path,&sample) || !io.Deserialize(path,&sample,nullptr))return false;
        obj=sample.GetObjectByName("Rotor");
        if(!matches(obj) || sample.GetObjects().size()!=2)return false;
        // A bad file must never replace a good document.
        std::ifstream input(path);
        std::ostringstream bytes;bytes<<input.rdbuf();
        auto reject=[&](const std::string& field,const std::string& replacement){
            auto text=bytes.str();
            auto pos=text.find(field);
            if(pos==std::string::npos)return false;
            text.replace(pos,field.size(),replacement);
            const auto bad=dir+"/invalid-component.Vanaheim";
            return Write(bad,text) && !io.Deserialize(bad,&sample,nullptr) &&
                sample.GetObjectByName("Rotor")==obj && matches(obj);
        };
        if(!reject("speed: -90","speed: 900") || !reject("version: 1","version: 2") ||
           !reject("spin:","unknown:"))return false;
        auto* transform=obj->GetComponent<TransformComponent>();
        obj->RuntimeUpdate(.5f);
        if(transform->GetLocalRotationRadians().y!=0 || !enabledField.Edit(*obj,1))return false;
        obj->RuntimeUpdate(.5f);
        return std::abs(transform->GetLocalRotationRadians().y+DirectX::XM_PIDIV4)<.0001f;
    }
    // Exercise the real panel on the disposable editor scene after shortcut smoke.
    bool SmokeRecoveryPanel(int frame){
        if(!Smoke() || !CanWrite() || Active()->GetObjects().empty())return false;
        settings=true;
        if(frame==65 || frame==66){
            Active()->GetObjects().front()->folder=frame==65?"Recovery A":"Recovery B";
            return Snapshot();
        }
        if(frame==67){
            const int newest=Pending();
            if(newest<0 || !Write(Slot(newest),"Scene: [truncated") || !RecoverPending() ||
               chain.Latest()==newest)return false;
        }
        return !Active()->GetObjects().empty() && Active()->GetObjects().front()->folder=="Recovery A" &&
            file.empty() && History().Dirty();
    }
    bool TestRecovery(){
        // Run only in the packaged WARP probe. Exercise the real writer and reader.
        // Isolate the small recovery fixture from the full GPU round trip later in this run.
        struct Isolation {
            EditorSession& owner;
            ResourceManager* original=Locator::GetResourceManagerService();
            ResourceManager assets;
            Scene fixture;
            explicit Isolation(EditorSession& session):owner(session){
                Locator::ProvideResourceService(&assets);
                owner.probe=&fixture;
                fixture.AddGameObject(new GameObject("Track"));
            }
            ~Isolation(){owner.probe=nullptr;Locator::ProvideResourceService(original);}
        } isolate(*this);
        const auto before=GameObject::LiveCount();
        const bool browser=TestBrowser() && GameObject::LiveCount()==before;
        std::ofstream(browser?"smoke-ui04.txt":"smoke-errors.txt",std::ios::app)
            <<"Search, duplicate, locks, undo/redo, round trip, runtime and invalid property: "<<browser<<std::endl;
        const bool registered=TestRegisteredComponents() && GameObject::LiveCount()==before;
        std::ofstream(registered?"smoke-components.txt":"smoke-errors.txt",std::ios::app)
            <<"Registry, limits, locks, duplicate, history, format 3, rejected schema, runtime tick, lifetimes: "
            <<registered<<std::endl;
        slots=2;
        auto* obj=Active()->GetObjectByName("Track");
        if(!Components::Add(*obj,Components::Kind::Point))return false;
        obj->GetComponent<LightComponent>()->data.power=31.f;
        const auto originalPath=dir+"/original.Vanaheim";
        auto readOriginal=[&](){
            std::ifstream source(originalPath,std::ios::binary);
            std::ostringstream bytes;bytes<<source.rdbuf();
            return bytes.str();
        };
        if(!SceneSerializer{}.Serialize(originalPath,Active()))return false;
        const auto originalBytes=readOriginal();
        if(originalBytes.empty())return false;
        file=originalPath;
        obj->folder="checkpoint-a";
        History().Bind(Active());
        History().MarkRecovered();
        due=0;Tick();
        if(Pending()!=0)return false;
        obj->folder="checkpoint-b";
        if(!Snapshot())return false;
        obj->folder="checkpoint-c";
        // Deny replacement of A at publication time. A failed save must leave B current.
        HANDLE held=CreateFileA(Slot(0).c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
        if(held==INVALID_HANDLE_VALUE)return false;
        const bool blocked=!Snapshot() && Pending()==1;
        CloseHandle(held);settings=false;
        if(!blocked || !Snapshot() || Pending()!=0 || !InterruptWriter())return false;
        // Recreate the document controller with no retained checkpoint state.
        EditorSession reopened;
        reopened.dir=dir;reopened.panel=panel;reopened.probe=Active();
        reopened.file=originalPath;
        if(reopened.Pending()!=0 || !reopened.RecoverPending() || !reopened.file.empty())return false;
        auto* restored=Active()->GetObjectByName("Track");
        bool valid=restored && restored->folder=="checkpoint-c" && History().Dirty()
            && restored->HasComponent<LightComponent>() && Active()->ResolveLighting().lights[0].intensity==31.f;
        // An unreadable newest slot must fall back through the same startup path.
        valid=valid && Write(Slot(0),"Scene: [truncated") && reopened.RecoverPending();
        restored=Active()->GetObjectByName("Track");
        valid=valid && restored && restored->folder=="checkpoint-b" && reopened.chain.Latest()==1 &&
            reopened.file.empty() && History().Dirty();
        // Keep both the in-memory scene and unrelated backups when the chain is exhausted.
        valid=valid && Write(BackupRoot()+"pending","0") && !reopened.RecoverPending() &&
            Active()->GetObjectByName("Track")==restored && Pending()==0;
        // A pre-hierarchy scene used GameObject markers and had no ObjectId or ParentId.
        std::ifstream input(Slot(1),std::ios::binary);
        std::ostringstream bytes;bytes<<input.rdbuf();
        auto legacy=bytes.str();
        const auto key=legacy.find("ObjectId:");
        if(key==std::string::npos)return false;
        legacy.replace(key,8,"GameObject");
        valid=valid && Write(dir+"/legacy.Vanaheim",legacy) && Load(dir+"/legacy.Vanaheim",true);
        restored=Active()->GetObjectByName("Track");
        valid=valid && restored && !restored->Parent();
        Write(dir+"/broken.Vanaheim","Scene: [broken");
        valid=valid && !Load(dir+"/broken.Vanaheim",true) && Active()->GetObjectByName("Track")==restored;
        if(restored)restored->folder.clear();
        SceneSerializer assets;
        const auto missing=dir+"/unavailable.obj";
        bool rejected=false;
        try{assets.ResolvePath(missing,false);}catch(const std::runtime_error&){rejected=true;}
        assets.resolveMissing=[this](const std::string&,bool){return Slot(1);};
        valid=valid && rejected && assets.ResolvePath(missing,false)==Slot(1);
        valid=valid && originalBytes==readOriginal() && file.empty();
        Retire();History().Commit();History().MarkSaved();
        return valid && Pending()==-1;
    }
};
