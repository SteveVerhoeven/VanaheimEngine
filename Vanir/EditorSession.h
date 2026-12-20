#pragma once
#include "EditorHistory.h"
#include "RecoveryChain.h"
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
    std::string Slot(int n)const{return dir+"/Auto-"+std::to_string(n)+".Vanaheim";}
    RecoveryChain chain;
    RecoveryChain ReadChain() const {
        std::ifstream input(dir+"/pending");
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
        if(ownsMarker)DeleteFileA((dir+"/pending").c_str());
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
public:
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
        if(path.empty() || as)path=WindowsUtils::FileDialogs::SaveFile("Vanaheim Scene (*.Vanaheim)\0*.Vanaheim\0");
        if(path.empty())return false;
        if(!SceneSerializer{}.Serialize(path,Active())){
            MessageBoxA(nullptr,"Save failed. Check free space, write access and scene data.","Vanir",MB_OK|MB_ICONERROR);
            return false;
        }
        file=path;h.MarkSaved();Retire();notice="Saved "+path;Schedule();return true;
    }
    bool Confirm(bool closing=false){
        auto& h=History();h.Bind(Active());h.Commit();
        if(h.Dirty()){
            int answer=MessageBoxA(Locator::GetWindowService()->GetWindowHandle(),
                "Save changes to the current scene?\nChoose Cancel to stay in the editor.",
                "Unsaved scene",MB_YESNOCANCEL|MB_ICONWARNING|MB_DEFBUTTON1);
            if(answer!=IDYES && answer!=IDNO)return false;
            if(answer==IDYES && !Save())return false;
        }
        if(closing){Preferences();Retire();}
        return true;
    }
    void NewDocument(){
        Retire();file.clear();notice.clear();History().Bind(Active());Schedule();
    }
    bool Snapshot(){
        if(!lock || lock==INVALID_HANDLE_VALUE)return false;
        auto& h=History();h.Bind(Active());h.Commit();
        const int n=chain.Target(nextSlot,slots);
        std::error_code ec;
        if(!file.empty() && std::filesystem::equivalent(file,Slot(n),ec)){
            notice="The next backup is the open scene. Save As outside Recovery first.";
            settings=true;
            return false;
        }
        auto updated=chain;
        updated.Publish(n,slots);
        if(!SceneSerializer{}.Serialize(Slot(n),Active()) || !Write(dir+"/pending",updated.Encode())){
            notice="Autosave failed. Check the recovery folder.";settings=true;return false;
        }
        chain=updated;ownsMarker=true;nextSlot=(n+1)%slots;
        Write(dir+"/next",std::to_string(nextSlot));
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
        if(std::ifstream(dir+"/next")>>n && n>=0 && n<slots)nextSlot=n;
        Schedule();
        n=Pending();
        if(n>=0 && !Smoke()){
            const auto response=MessageBoxA(nullptr,"An unclosed autosave was found. Open it as an unsaved scene?\nBackups are also available under Recovery.",
                "Vanir recovery",MB_YESNO|MB_ICONQUESTION);
            if(response==IDYES)RecoverPending();
            else DeleteFileA((dir+"/pending").c_str());
        }else if(n<0 && !Smoke() && GetFileAttributesA((dir+"/pending").c_str())!=INVALID_FILE_ATTRIBUTES){
            notice="Unreadable recovery marker. Choose a backup below to open an unsaved copy.";
            settings=true;
        }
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
        auto current=[this](){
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
        valid=valid && current()==example;
        apply("");
        apply("viewport1 0 0 1");
        valid=valid && current()==example;
        apply(original.str());
        return valid && current()==original.str();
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
        valid=valid && Write(dir+"/pending","0") && !reopened.RecoverPending() &&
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
