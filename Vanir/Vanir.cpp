#include "VanirPCH.h"
#include "PrefabPanel.h"
#include "CameraTools.h"
#include "Blockout.h"
#include "ExampleScenes.h"
#include "ControlHelp.h"
#include "Vanir.h"
#include "ProfilerUI.h"
#include "BoundProfilerExport.h"
#include "EditorHistory.h"
#include "EditorSession.h"
#include "DockWorkspace.h"
#include "HistorySmoke.h"
#include "ObjectCreation.h"
#include "OrganisationSmoke.h"
#include "AssetShelf.h"
#include "Landscape.h"
#include "PlayControls.h"
#include "LivePropertiesSmoke.h"
#include "PhysicsSmoke.h"
#include "InteractionSmoke.h"
#include "HealthSmoke.h"
#include "RelaySmoke.h"
#include "ColdwatchMission.h"

#include <SceneManager.h>
#include <GeneratorManager.h>
#include <NoiseGenerator.h>

#include <Timer.h>
#include <fstream>
#include <chrono>

// ImGui
#include "backends\imgui_impl_dx11.h"
#include "backends\imgui_impl_win32.h"

// Vanaheim Engine
#include "Window.h"
#include "Graphics.h"
#include <Mesh.h>
#include "SceneSerializer.h"
#include "Scene.h"
#include "UI.h"

#include "SaveSceneCommand.h"
#include "OpenSceneCommand.h"
#include "CreateNewSceneCommand.h"

#include "MoveCameraCommand.h"
#include "RotateCameraCommand.h"

Vanir::Vanir(const std::string& name)
      : Application(name)
      , m_EngineFullScreen(false)
      , m_pTitlebarUI(nullptr)
      , m_pMenubarUI(nullptr)
      , m_pWindow(nullptr)
      , m_pMainViewport(nullptr)
      , m_pUIs(std::vector<UI*>())
{}
Vanir::~Vanir()
{
    if(m_pWindow)m_pWindow->confirmClose={};
    StopPlay();
    EditorSession::Get().ReleaseTabs();
    ShutdownImGui();
    DELETE_POINTERS(m_pUIs, m_pUIs.size());
}

void Vanir::Initialize()
{
    m_pWindow = Locator::GetWindowService();
    Graphics* pGraphics{ Locator::GetGraphicsService() };

    InitializeImGui(m_pWindow, pGraphics);

    // Scene cam inputs
    {
        InputManager* pInputManager{ Locator::GetInputManagerService() };

        MoveDirection_Flags moveDirForward{};
        moveDirForward |= MoveDirection_Flags::FORWARD;
        MoveDirection_Flags moveDirBackward{};
        moveDirBackward |= MoveDirection_Flags::BACKWARD;
        MoveDirection_Flags moveDirLeft{};
        moveDirLeft |= MoveDirection_Flags::LEFT;
        MoveDirection_Flags moveDirRight{};
        moveDirRight |= MoveDirection_Flags::RIGHT;

        pInputManager->AddBaseKeyToMap(ControllerButton::ButtonUp, KeyboardButton::W, MouseButton::RMB, ButtonPressType::BUTTON_RELEASED, "MOVE_FORWARD", new MoveCameraCommand(moveDirForward));
        pInputManager->AddBaseKeyToMap(ControllerButton::ButtonDown, KeyboardButton::S, MouseButton::RMB, ButtonPressType::BUTTON_RELEASED, "MOVE_BACKWARD", new MoveCameraCommand(moveDirBackward));
        pInputManager->AddBaseKeyToMap(ControllerButton::ButtonLeft, KeyboardButton::A, MouseButton::RMB, ButtonPressType::BUTTON_RELEASED, "MOVE_LEFT", new MoveCameraCommand(moveDirLeft));
        pInputManager->AddBaseKeyToMap(ControllerButton::ButtonRight, KeyboardButton::D, MouseButton::RMB, ButtonPressType::BUTTON_RELEASED, "MOVE_RIGHT", new MoveCameraCommand(moveDirRight));
        pInputManager->AddBaseKeyToMap(ControllerButton::ButtonLThumbStick, KeyboardButton::NoAction, MouseButton::RMB, ButtonPressType::BUTTON_HOLD, "ROTATE", new RotateCameraCommand());
    }
}
void Vanir::PostInitialize()
{
    InspectorUI* pInspectorUI{ new InspectorUI() };
    AddUI(pInspectorUI);

    ConsoleUI* pConsoleUI{ new ConsoleUI() };
    AddUI(pConsoleUI);

    ViewportUI* pViewportUI{ new ViewportUI() };
    AddUI(pViewportUI);

    HierarchyUI* pHierarchyUI{ new HierarchyUI() };
    AddUI(pHierarchyUI);

    CameraViewportUI* pCameraViewportUI{ new CameraViewportUI() };
    AddUI(pCameraViewportUI);

    ContentBrowserUI* pContentBrowserUI{ new ContentBrowserUI() };
    AddUI(pContentBrowserUI);

    m_pTitlebarUI = new TitlebarUI();
    AddUI(m_pTitlebarUI);

    m_pMenubarUI = new MenubarUI();
    AddUI(m_pMenubarUI);

    InitializeUIs();
    EditorSession::Get().BindViewport(pViewportUI);
    EditorSession::Get().Start(pInspectorUI,false);

    // Create editor commands
    CreateNewSceneCommand* pCreateNewSceneCommand = new CreateNewSceneCommand(pHierarchyUI, pInspectorUI);
    SaveSceneCommand* pSaveSceneCommand = new SaveSceneCommand();
    OpenSceneCommand* pOpenSceneCommand = new OpenSceneCommand();
    m_pMenubarUI->SetSceneCommands(pCreateNewSceneCommand, pSaveSceneCommand, pOpenSceneCommand);

    // MenubarUI owns the file commands. Dispatch them once via the editable
    // ImGui bindings instead of also polling fixed Win32 combinations.
}

void Vanir::StopPlay()
{
    m_startPlay=m_stopPlay=m_mission=m_replay=false;
    if(!m_play)return;
    m_live.reset();
    m_play.reset();
    m_focusViewport=true;
}

bool Vanir::CloseDocument(const std::function<bool()>& confirm)
{
    StopPlay();
    return confirm();
}

void Vanir::Update()
{
    if(m_stopPlay)StopPlay();
    if(m_replay){
        StopPlay();
        RequestMission();
    }
    if(m_startPlay && !m_play){
        m_startPlay=false;
        try{
            auto* source=Locator::GetSceneManagerService()->GetActiveGameScene();
            if(!source || !source->GetSceneCamera())throw std::runtime_error("No active scene camera.");
            auto* inspector=GetUI<InspectorUI>();
            inspector->History().Bind(source);
            inspector->History().Commit();
            const auto snapshot=SceneSerializer{}.Snapshot(*source);
            auto* active=CameraTools::Active(*source);
            m_play=PlaySession::Start(snapshot,active?*active:*source->GetSceneCamera());
            m_live=std::make_unique<LiveProperties>(*source,*m_play,inspector->History());
            if(auto* obj=inspector->GetHighlightedCameraGameobject())m_play->selected=obj->ObjectId();
            return;
        }catch(const std::exception& ex){
            StopPlay();
            if(GetEnvironmentVariableA("VANAHEIM_SMOKE",nullptr,0))
                std::ofstream("smoke-errors.txt",std::ios::app)<<"Play startup: "<<ex.what()<<std::endl;
            else MessageBoxA(m_pWindow->GetWindowHandle(),ex.what(),"Could not start Play",MB_ICONERROR|MB_OK);
        }
    }
    if(m_play){
        m_play->Advance(Locator::GetTimerService()->GetElapsedTime());
        return;
    }
    Landscape::Tick(*Locator::GetSceneManagerService()->GetActiveGameScene());
    Shelf::Tick(*Locator::GetSceneManagerService()->GetActiveGameScene());
    const size_t windowAmount{ m_pUIs.size() };
    for (size_t i{}; i < windowAmount; ++i)
        m_pUIs[i]->Update();
}
void Vanir::FixedUpdate()
{
    if(m_play)return;
    const size_t windowAmount{ m_pUIs.size() };
    for (size_t i{}; i < windowAmount; ++i)
        m_pUIs[i]->FixedUpdate();
}

void Vanir::SyncPanels(bool restore)
{
    UI* panels[]={GetUI<ViewportUI>(),GetUI<HierarchyUI>(),GetUI<InspectorUI>(),
        GetUI<ContentBrowserUI>(),GetUI<CameraViewportUI>(),GetUI<ConsoleUI>()};
    unsigned bit=1;
    if(!restore)editorLayout.panels=0;
    for(auto* panel:panels){
        if(restore)*panel->CanRenderUI()=(editorLayout.panels&bit)!=0;
        else if(*panel->CanRenderUI())editorLayout.panels|=bit;
        bit<<=1;
    }
}

void Vanir::Prerender()
{
    if(!m_play && EditorSession::Get().ApplyPendingLayout())SyncPanels(true);
    ImGui_ImplDX11_NewFrame();
    ImGui_ImplWin32_NewFrame();
    ControlHelp::SmokeInput();
    if(ControlHelp::Smoke()){
        const int next=ImGui::GetFrameCount()+1;
        auto& io=ImGui::GetIO();
        Shelf::BrushInput(next);
        LiveSmoke::Input(next);
        if(next==65)io.AddKeyEvent(ImGuiKey_F6,false);
        if(next==71 || next==72 || next==74 || next==75)io.AddKeyEvent(ImGuiKey_Enter,next==71 || next==74);
        if(next==61 || next==62)io.AddKeyEvent(ImGuiKey_F5,next==61);
        if(next>=62 && next<=64)io.AddKeyEvent(ImGuiKey_F6,next!=63);
    }
    ImGui::NewFrame();
    if(m_play)return;

    auto* inspector=GetUI<InspectorUI>();
    auto& history=inspector->History();
    auto activeScene=[](){return Locator::GetSceneManagerService()->GetActiveGameScene();};
    history.Bind(activeScene());
    EditorSession::Get().Start(inspector);
    if(ControlHelp::Smoke()){
        const int n=ImGui::GetFrameCount();
        if(n==69){
            EditorSession::Get().settings=false;
            inspector->SetHighlightedGameObject(nullptr);
            history.show=false;
        }
        if(n==65){
            history.show=false;
            Shortcuts::open=false;
        }
        if(n>=65 && n<=68 && !EditorSession::Get().SmokeRecoveryPanel(n))
            std::ofstream("smoke-errors.txt",std::ios::app)<<"VE-QOL-10 recovery panel failed "<<n<<std::endl;
        if(n==60){
            history.show=false;
            Shortcuts::open=true;
            Shortcuts::BeginCapture(Shortcuts::History);
        }
        if(n==62)Shortcuts::BeginCapture(Shortcuts::History);
    }
    Shortcuts::Poll();
    if(!m_layoutLoaded && EditorSession::Get().Ready()){
        SyncPanels(true);
        m_layoutLoaded=true;
    }
    if(ControlHelp::Smoke()){
        const int n=ImGui::GetFrameCount();
        Blockout::Smoke(n,*activeScene(),*inspector);
        Examples::Smoke(n);
        HistorySmoke::Run(n,*activeScene(),*inspector);
        OrganisationSmoke::Run(n,*activeScene(),*inspector);
        GetUI<ViewportUI>()->SmokeGizmos(n,*activeScene(),*inspector);
        GetUI<ViewportUI>()->SmokeSnap(n,*activeScene(),*inspector);
        GetUI<ViewportUI>()->SmokeViews(n,*activeScene(),*inspector);
        if(n==11)editorLayout.viewTools=false;
        if(n==12)editorLayout.viewTools=true;
        if(n==16)editorLayout.transform=editorLayout.advice=false;
        if(n==24){
            if(auto* panel=ImGui::FindWindowByName("Inspector"))ImGui::SetScrollY(panel,0.f);
            editorLayout.assets=1;
        }
        if(n==25)editorLayout.viewTools=false;
        if(n==26){
            editorLayout.viewTools=true;
            editorLayout.transform=true;
            editorLayout.hierarchy=false;
        }
    }
    if(!m_pWindow->confirmClose)m_pWindow->confirmClose=[this](){
        return CloseDocument([](){return EditorSession::Get().Confirm(true);});
    };
    if(ControlHelp::Smoke()){
        if(ImGui::GetFrameCount()==105)EditorSession::Get().layoutWindow=false;
        if(ImGui::GetFrameCount()==131){
            PrefabPanel::open=false;Blockout::open=false;history.show=false;
            *GetUI<HierarchyUI>()->CanRenderUI()=true;
            ImGui::SetWindowFocus("Hierarchy");
        }
        EditorSession::Get().SmokeTabs(ImGui::GetFrameCount());
        PrefabPanel::Smoke(ImGui::GetFrameCount());
        GetUI<ContentBrowserUI>()->SmokeBrowser(ImGui::GetFrameCount());
        Shelf::BrushSmoke(ImGui::GetFrameCount());
        LiveSmoke::Editor(ImGui::GetFrameCount(),*this,*inspector);
        if(ImGui::GetFrameCount()==175 && GetEnvironmentVariableA("GITHUB_ACTIONS",nullptr,0)){
            EditorSession::Get().OpenTab();
            BuildSignalStation(*activeScene());
            RequestPlay();
        }
    }
    OpenDockSpace();
    history.Bind(activeScene());
    if(!ImGui::GetIO().WantTextInput && !ImGui::IsMouseDown(0)){
        auto* current=inspector->GetHighlightedCameraGameobject();
        if(current && Shortcuts::Hit(Shortcuts::Remove) && history.Erase(inspector->Selection()))
            inspector->SetHighlightedGameObject(nullptr);
        else{
            if(current && Shortcuts::Hit(Shortcuts::Copy)){
                history.clipboard=SceneSerializer{}.CopyBranch(*activeScene(),current);
                if(history.clipboard.empty()){history.message="Branch could not be copied.";history.show=true;}
            }
            if(!history.clipboard.empty() && Shortcuts::Hit(Shortcuts::Paste)){
                if(auto* obj=SceneSerializer{}.PasteBranch(*activeScene(),history.clipboard)){
                    history.Label("Paste branch");inspector->SetHighlightedGameObject(obj);
                }else{history.message="Paste failed. Check source textures.";history.show=true;}
            }
        }
    }
    if(GetEnvironmentVariableA("VANAHEIM_SMOKE",nullptr,0)){
        if(ImGui::GetFrameCount()==3){
            history.show=true;
            const auto origin=ImGui::GetMainViewport()->Pos;
            ImGui::SetNextWindowPos({origin.x+48,origin.y+92},ImGuiCond_Always);
        }else if(ImGui::GetFrameCount()==4)history.show=false;
    }
    if(Shortcuts::Hit(Shortcuts::History))history.show=!history.show;
    history.Draw();
    if(ControlHelp::Smoke() && Shortcuts::open){
        const auto origin=ImGui::GetMainViewport()->Pos;
        ImGui::SetNextWindowPos({origin.x+420,origin.y+92},ImGuiCond_Always);
    }
    Shortcuts::Draw([](const Shortcuts::Map& keys){return EditorSession::Get().SaveKeys(keys);});
    if(ControlHelp::Smoke()){
        const int n=ImGui::GetFrameCount();
        auto fail=[](const char* reason){std::ofstream("smoke-errors.txt",std::ios::app)<<"VE-QOL-11 "<<reason<<std::endl;};
        if(n==61 && (Shortcuts::bindings.keys[Shortcuts::History]!="Ctrl+H" ||
            Shortcuts::message.find("Play")==std::string::npos || m_startPlay))fail("conflict or input leaked");
        if(n==62 && (Shortcuts::bindings.keys[Shortcuts::History]!="F6" || history.show))fail("binding failed");
        if(n==63){
            Shortcuts::Map fromDisk;
            if(!EditorSession::Get().ReadKeys(fromDisk) || fromDisk.keys!=Shortcuts::bindings.keys ||
                fromDisk.keys[Shortcuts::History]!="F6")fail("shortcut reload failed");
            else{
                Shortcuts::bindings=fromDisk;
                Shortcuts::message="Reloaded shortcuts from disk.";
            }
        }
        if(n==64){
            if(!history.show || !Shortcuts::Hit(Shortcuts::History))fail("rebound key did not open History");
            else std::ofstream("smoke-qol11.txt")<<"VE-QOL-11 conflict rejection, F6 reassignment, disk reload and History dispatch passed\n";
        }
    }
    Shelf::BrushPanel();
    Blockout::Palette();
    Examples::Draw();
    if(ControlHelp::Smoke() && ImGui::GetFrameCount()>=65 && ImGui::GetFrameCount()<=68){
        const auto pos=ImGui::GetMainViewport()->Pos;
        ImGui::SetNextWindowPos({pos.x+24,pos.y+90},ImGuiCond_Always);
        ImGui::SetNextWindowSize({440,410},ImGuiCond_Always);
        ImGui::SetNextWindowFocus();
    }
    EditorSession::Get().Draw();
    auto& session=EditorSession::Get();
    if(ControlHelp::Smoke() && ImGui::GetFrameCount()>=100 && ImGui::GetFrameCount()<=104){
        const auto n=ImGui::GetFrameCount();
        session.layoutWindow=true;
        const auto pos=ImGui::GetMainViewport()->Pos;
        ImGui::SetNextWindowPos({pos.x+24,pos.y+90},ImGuiCond_Always);
        auto fail=[](const char* reason){std::ofstream("smoke-errors.txt",std::ios::app)<<"VE-QOL-14 "<<reason<<std::endl;};
        if(n==100 || n==101){
            editorLayout.panels=n==100?63u:7u;
            editorLayout.hierarchy=n==100;
            SyncPanels(true);
            if(!session.SaveLayout(n-100,n==100?"Scene editing":"Focus"))fail("save");
            if(n==101)session.pendingLayout=0;
        }
        if(n==102){
            if(editorLayout.panels!=63 || !editorLayout.hierarchy || session.layoutStatus!="Loaded Scene editing")fail("first layout");
            session.pendingLayout=1;
        }
        if(n==103){
            if(editorLayout.panels!=7 || editorLayout.hierarchy || session.layoutStatus!="Loaded Focus")fail("second layout");
            std::ofstream(session.LayoutPath(2))<<"truncated";
            session.pendingLayout=2;
        }
        if(n==104){
            if(editorLayout.panels!=63 || !editorLayout.hierarchy || session.layoutStatus!="Invalid layout. Restored defaults.")fail("fallback");
            else std::ofstream("smoke-qol14.txt")<<"VE-QOL-14 named layouts, switching and corrupt preset recovery passed\n";
        }
    }
    session.DrawLayouts();
    PrefabPanel::Draw();
    if(GetEnvironmentVariableA("VANAHEIM_SMOKE",nullptr,0)){
        const auto frame=ImGui::GetFrameCount();
        Locator::GetGraphicsService()->editorView=frame==10?2:frame==6?6:0;
        if(frame==6 || frame==7)Locator::GetSceneCameraService()->SetOrthoHeight(frame==6?18.f:0.f);
    }
    if(ImGui::GetFrameCount()==12 && GetEnvironmentVariableA("VANAHEIM_SMOKE",nullptr,0))
        inspector->SetHighlightedGameObject(nullptr);
    const auto selection=inspector->Selection();
    if(!ImGui::GetIO().WantTextInput && !ImGui::IsMouseDown(0) && Shortcuts::Hit(Shortcuts::Isolate))
        history.ToggleIsolation(selection);
    history.UpdateIsolation();
    Locator::GetGraphicsService()->SetSelection(selection);
}
bool Vanir::PreSideCamRender()
{
    CameraTools::rendered=false;
    CameraTools::gameFrame=Locator::GetGraphicsService()->gameView;
    auto* scene=Locator::GetSceneManagerService()->GetActiveGameScene();
    auto* object=CameraTools::gameFrame?CameraTools::Active(*scene):
        GetUI<InspectorUI>()->GetHighlightedCameraGameobject();
    auto* lens=object?object->GetComponent<CameraComponent>():nullptr;
    if(!lens || (!CameraTools::gameFrame && !lens->previewEnabled))return false;
    Locator::ProvideRenderCameraService(lens);
    CameraTools::rendered=true;
    return true;
}
namespace
{
    bool CheckMeshEdit(InspectorUI& panel,GameObject* track,GameObject* barrier,GameObject* copy)
    {
        auto renders=[](GameObject* obj){return obj->GetComponent<RenderComponent>()->GetCanRenderComponent();};
        if(!copy || renders(copy) || renders(barrier) || !renders(track))return false;
        copy->locked=true;
        panel.SetHighlightedGameObject(track);
        panel.Select(barrier,true);
        panel.Select(copy,true);
        const auto meshes=panel.SelectedMeshes();
        bool valid=meshes.Mixed() && meshes.locked==1 && meshes.editable.size()==2;
        panel.SetMeshRendering(true);
        valid=valid && renders(track) && renders(barrier) && !renders(copy);
        panel.Restore(false);
        valid=valid && renders(track) && !renders(barrier) && !renders(copy);
        panel.Restore(true);
        valid=valid && renders(track) && renders(barrier) && !renders(copy);
        panel.SetMeshRendering(false);
        valid=valid && !renders(track) && !renders(barrier);
        panel.Restore(false);
        valid=valid && renders(track) && renders(barrier);
        panel.History().ToggleIsolation({track});
        valid=valid && copy->Hidden() && !renders(copy) && renders(barrier);
        panel.History().ClearIsolation();
        copy->locked=false;
        panel.SetHighlightedGameObject(nullptr);
        return valid;
    }

    // Exercise history in an isolated scene, including a clipboard round trip.
    bool CheckLargeHistory(){
        using Clock=std::chrono::steady_clock;
        Scene scene;
        EditorHistory h;
        h.limit=4;
        for(int i=0;i<2048;++i){
            auto* item=new GameObject("Probe");
            scene.AddGameObject(item);
            if(i%16 && !item->Reparent(scene.GetObjects()[i-1],false))return false;
        }
        h.Bind(&scene);
        auto* root=scene.GetObjects().front();
        auto* second=scene.GetObjects()[16];
        auto* third=scene.GetObjects()[32];
        if(!h.Attach({second,third},root) || second->Parent()!=root || third->Parent()!=root || h.Attach({root},third))return false;
        h.Restore(false);
        if(second->Parent() || third->Parent() || !h.Attach({third},root,true) || scene.GetObjects().front()!=third)return false;
        h.Restore(false);
        if(scene.GetObjects().front()!=root)return false;
        h.ToggleIsolation({second});
        if(!root->Hidden() || second->Hidden() || scene.GetObjects()[17]->Hidden())return false;
        h.ClearIsolation();
        if(root->Hidden())return false;
        const auto start=Clock::now();
        for(int i=0;i<8;i++)h.Commit();
        const auto scans=Clock::now();
        if(!h.Erase({root}) || scene.GetObjects().size()!=2032)return false;
        for(int i=0;i<3;i++){
            h.Restore(false);
            if(scene.GetObjects().size()!=2048 || scene.GetObjects()[1]->Parent()!=root)return false;
            h.Restore(true);
            if(scene.GetObjects().size()!=2032)return false;
        }
        const auto replay=Clock::now();
        for(int i=1;i<=6;i++){
            scene.GetObjects()[0]->folder=std::to_string(i);h.Commit();
        }
        for(int i=0;i<4;i++)h.Restore(false);
        if(h.Can(false) || scene.GetObjects()[0]->folder!="2")return false;
        scene.GetObjects()[0]->locked=true;h.Commit();
        if(h.Can(true) || h.Erase({scene.GetObjects()[0]}))return false;
        std::ofstream("smoke-stress.txt")<<"objects=2048 depth=16 idleScanMeanUs="
            <<std::chrono::duration_cast<std::chrono::microseconds>(scans-start).count()/8
            <<" deleteAndThreeUndoRedoMs="<<std::chrono::duration_cast<std::chrono::milliseconds>(replay-scans).count()<<std::endl;
        return true;
    }
    bool CheckTransformHistory(InspectorUI& inspector)
    {
        Scene sample;
        auto& history=inspector.History();
        history.Bind(&sample);
        auto* a=new GameObject("History probe");
        auto* b=new GameObject("Sibling");
        sample.AddGameObject(a);sample.AddGameObject(b);
        history.Commit();
        auto* t=a->GetComponent<TransformComponent>();
        inspector.SetHighlightedGameObject(a);
        t->Translate(1,2,3);history.Commit();
        inspector.SetHighlightedGameObject(b);
        b->GetComponent<TransformComponent>()->Scale(2,2,2);
        history.Commit();history.Restore(false);history.Restore(false);
        bool valid=t->GetPosition().x==0 && b->GetComponent<TransformComponent>()->GetScale().x==1;
        history.Restore(true);history.Restore(true);
        valid=valid && t->GetPosition().x==1 && b->GetComponent<TransformComponent>()->GetScale().x==2;
        b->AddComponent(new CameraComponent());
        b->GetComponent<CameraComponent>()->SetNear(.4f);
        history.Commit();history.Restore(false);
        valid=valid && !b->HasComponent<CameraComponent>();
        history.Restore(true);
        valid=valid && b->HasComponent<CameraComponent>() && b->GetComponent<CameraComponent>()->GetNear()==.4f;
        valid=valid && b->Reparent(a);
        history.Commit();
        valid=valid && Components::Add(*a,Components::Kind::Spot) && !Components::Add(*a,Components::Kind::Point);
        history.Commit();
        auto* light=a->GetComponent<LightComponent>();
        if(!light)return false;
        light->data.power=7.f;
        history.Commit();
        const auto lit=sample.ResolveLighting();
        valid=valid && lit.lights[0].intensity==7.f && lit.lights[0].coneCosine>0 && lit.lights[0].position[0]==1.f;
        history.Restore(false);
        valid=valid && light->data.power==12.f;
        history.Restore(true);
        a->RemoveComponent<LightComponent>();history.Commit();history.Restore(false);
        valid=valid && a->HasComponent<LightComponent>() && a->GetComponent<LightComponent>()->data.power==7.f;
        auto data=SceneSerializer{}.CopyBranch(sample,a);
        valid=valid && history.Erase({a}) && sample.GetObjects().empty();
        history.Restore(false);
        valid=valid && sample.GetObjects().size()==2 && b->Parent()==a;
        history.Restore(true);
        auto* copy=SceneSerializer{}.PasteBranch(sample,data);
        history.Commit();
        valid=valid && copy && copy->HasComponent<LightComponent>() && copy->GetComponent<LightComponent>()->data.power==7.f && sample.GetObjects().size()==2 && sample.GetObjects().back()->Parent()==copy;
        history.Restore(false);
        valid=valid && sample.GetObjects().empty();
        history.Restore(true);
        valid=valid && sample.GetObjects().size()==2;
        // Exercise the same object factory and grouped history used by Add Object > Lights.
        const auto initialPalette=Blockout::open;
        valid=valid && ObjectCreation::Execute(sample,inspector,ObjectCreation::entries[2]) && Blockout::open;
        Blockout::open=initialPalette;
        const int types[]={LightProperties::Point,LightProperties::Spot,LightProperties::Directional};
        const char* names[]={"Point light","Spot light","Directional light"};
        const auto initialCount=sample.GetObjects().size();
        valid=valid && !sample.AddLight(Components::Kind::Camera);
        for(int i=0;i<3;++i){
            GameObject* created=nullptr;
            const auto prior=history.RevisionId();
            if(!ObjectCreation::Execute(sample,inspector,ObjectCreation::entries[i+3]))return false;
            created=inspector.GetHighlightedCameraGameobject();
            if(!created)return false;
            auto* component=created->GetComponent<LightComponent>();
            valid=valid && component && component->data.type==types[i] &&
                component->data.power==(i==2?2.5f:12.f) &&
                sample.GetObjectByName(names[i])==created && !created->Parent() &&
                created->GetComponent<TransformComponent>()->GetPosition().z==0.f;
            valid=valid && inspector.GetHighlightedCameraGameobject()==created;
            history.Restore(false);
            valid=valid && history.RevisionId()==prior && !sample.GetObjectByName(names[i]) && inspector.Selection().empty();
            history.Restore(true);
            valid=valid && sample.GetObjectByName(names[i])==created && created->GetComponent<LightComponent>() &&
                created->GetComponent<LightComponent>()->data.type==types[i];
        }
        auto* second=sample.AddLight(Components::Kind::Point);
        valid=valid && second && sample.GetObjectByName("Point light 2")==second && sample.GetObjects().size()==initialCount+4;
        history.Commit();
        for(int i=0;i<2;++i){
            const auto prior=history.RevisionId();
            const auto count=sample.GetObjects().size();
            if(!ObjectCreation::Execute(sample,inspector,ObjectCreation::entries[i]))return false;
            auto* made=inspector.GetHighlightedCameraGameobject();
            valid=valid && made && sample.GetObjects().size()==count+1 &&
                made->HasComponent<CameraComponent>()==(i==1);
            history.Restore(false);
            valid=valid && history.RevisionId()==prior && sample.GetObjects().size()==count && inspector.Selection().empty();
            history.Restore(true);
            valid=valid && sample.GetObjects().size()==count+1;
        }
        inspector.SetHighlightedGameObject(nullptr);
        std::ofstream(valid?"smoke-light-objects.txt":"smoke-errors.txt",std::ios::app)
            <<"Add Object light factory: three types, unique names, selection, grouped undo/redo: "<<valid<<std::endl;
        return valid;
    }
}

namespace {
    std::string ReadPlayFixture(){
        std::ifstream input("smoke-roundtrip.Vanaheim",std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(input),std::istreambuf_iterator<char>());
    }
}

void Vanir::TestPlay()
try
{
    auto check=[](bool pass,const char* why){if(!pass)throw std::runtime_error(why);};
    auto* scenes=Locator::GetSceneManagerService();
    auto* source=scenes->GetActiveGameScene();
    auto* eye=source->GetSceneCamera();
    auto* camera=Locator::GetSceneCameraService();
    auto* original=Locator::GetResourceManagerService();
    auto* inspector=GetUI<InspectorUI>();
    auto* barrier=source->GetObjectByName("Barrier 1");
    check(barrier && camera,"Missing editor fixture");
    inspector->SetHighlightedGameObject(barrier);
    const auto selection=inspector->Selection();
    const auto position=eye->GetComponent<TransformComponent>()->GetPosition();
    const auto saved=ReadPlayFixture();
    check(!saved.empty() && !selection.empty(),"Missing scene or selection");
    TestFloors(*source,*eye);
    TestPhysicsPlay(*eye);
    TestPlayerMovement(*eye);
    TestInteractions(*eye);
    TestHealth(*eye);
    TestRelayRun(*eye);
    TestSignalStation(*eye);
    Scene sample;
    auto* rotor=new GameObject("Test rotor");
    sample.AddGameObject(rotor);
    rotor->hidden=true;
    EditorHistory edits;
    edits.Bind(&sample);
    check(Components::spin.Add(*rotor),"Add behaviour");
    edits.Commit();
    const auto revision=edits.RevisionId();
    const auto bytes=SceneSerializer{}.Snapshot(sample);
    const auto before=GameObject::LiveCount();
    auto restored=[&](){
        return !scenes->Playing() && scenes->GetActiveGameScene()==source &&
            camera==Locator::GetSceneCameraService() && original==Locator::GetResourceManagerService() &&
            GameObject::LiveCount()==before;
    };
    bool rejected=false;
    try{m_play=PlaySession::Start("Scene: Broken\nGameObjects: [{}]",*eye);}
    catch(const std::exception&){rejected=true;}
    check(rejected && restored(),"Failed startup leaked runtime state");
    for(int i=0;i<10;++i){
        m_play=PlaySession::Start(bytes,*eye);
        auto& world=m_play->World();
        auto* clone=world.GetObjectByName("Test rotor");
        check(clone && !clone->Hidden() && rotor->Hidden(),"Editor hiding leaked into Play");
        check(clone && clone!=rotor && world.GetSceneCamera()!=eye &&
            Locator::GetResourceManagerService()!=original && scenes->Playing(),"Shared runtime state");
        const auto life=clone->Lifetime();
        auto* transform=clone->GetComponent<TransformComponent>();
        auto yaw=[&](){return transform->GetLocalRotationRadians().y;};
        auto* view=world.GetSceneCamera()->GetComponent<TransformComponent>();
        const float initial=view->GetLocalRotationRadians().y;
        m_play->Advance(1.f/60.f);
        const float first=yaw();
        check(m_play->Ticks()==1 && first>0,"Runtime tick");
        m_play->Pause(true);
        m_play->input.turn=1;
        m_play->Advance(1.f);
        check(yaw()==first && m_play->Ticks()==1 && view->GetLocalRotationRadians().y==initial,"Pause advanced");
        m_play->Step();
        m_play->Advance(1.f);
        check(m_play->Paused() && m_play->Ticks()==2 && std::abs(yaw()-2*first)<.00001f &&
            std::abs(scenes->PlayTime()-2.f/60.f)<.00001f,"Step duration");
        m_play->Pause(false);
        m_play->input.turn=1;
        m_play->Advance(1.f/60.f);
        check(m_play->Ticks()==3 && view->GetLocalRotationRadians().y!=initial,"Resume input");
        m_play->Inspect(clone);
        transform->Translate(10,20,30);
        clone->GetComponent<SpinComponent>()->enabled=false;
        if(i==9)check(CloseDocument(restored),"Close did not release play before document prompt");
        else StopPlay();
        check(life.expired() && restored() && inspector->Selection()==selection,"Selection or lifetime changed");
    }
    const auto after=eye->GetComponent<TransformComponent>()->GetPosition();
    check(position.x==after.x && position.y==after.y && position.z==after.z &&
        SceneSerializer{}.Snapshot(sample)==bytes && saved==ReadPlayFixture(),"Source or camera changed");
    check(edits.Dirty() && edits.Can(false) && edits.RevisionId()==revision,"Lost edit history");
    edits.Restore(false);
    check(!rotor->GetComponent<SpinComponent>() && !edits.Dirty(),"Undo after play");
    edits.Restore(true);
    check(rotor->GetComponent<SpinComponent>() && edits.Dirty(),"Redo after play");
    std::ofstream("smoke-play.txt")<<"Cycles=10 liveBefore="<<before<<" liveAfter="<<GameObject::LiveCount()
        <<"\nFailed load, close cleanup, pause, single step, resume input, runtime edits: pass"
        <<"\nScene bytes, selection, camera, dirty state, undo and redo: pass"<<std::endl;
}
catch(const std::exception& ex){
    StopPlay();
    std::ofstream("smoke-errors.txt",std::ios::app)<<"Play test: "<<ex.what()<<std::endl;
}

void Vanir::Render()
{
    if(m_play){
        const int frame=ImGui::GetFrameCount();
        const bool liveTest=ControlHelp::Smoke() && frame>=158 && frame<=168;
        if(liveTest)LiveSmoke::Runtime(frame,*m_play,*m_live);
        m_stopPlay=DrawPlayControls(*m_play,*m_live,m_mission,liveTest?&LiveSmoke::applyPoint:nullptr);
        if(ControlHelp::Smoke() && frame>=176 && frame<=181){
            if(frame==181)m_stopPlay=true;
            return;
        }
        if(liveTest){
            if(frame==160 || frame==168)m_stopPlay=true;
            return;
        }
        if(m_mission){
            m_replay=m_play->Complete() && ImGui::IsKeyPressed(ImGuiKey_Enter,false);
            return;
        }
        if(GetEnvironmentVariableA("VANAHEIM_SMOKE",nullptr,0)){
            const auto* obj=m_play->World().GetObjectByName("Barrier 1");
            const bool valid=ImGui::GetFrameCount()==8 && obj &&
                obj->GetComponent<RenderComponent>()->GetCanRenderComponent() &&
                m_play->World().GetShadowDraws()>0 && SUCCEEDED(Locator::GetGraphicsService()->CapturePlay());
            std::ofstream(valid?"smoke-play.txt":"smoke-errors.txt",std::ios::app)
                <<"Play viewport, unsaved mesh flag, shadows and readback: "<<valid<<std::endl;
            m_stopPlay=true;
        }
        return;
    }
    if (ImGui::GetFrameCount()==2 && GetEnvironmentVariableA("VANAHEIM_SMOKE",nullptr,0))
    {
        const bool preferences=EditorSession::Get().TestViewportPreferences();
        std::ofstream(preferences?"smoke-viewport.txt":"smoke-errors.txt",std::ios::app)
            <<"Viewport preferences round trip and legacy defaults: "<<preferences<<std::endl;
        const bool recovered=EditorSession::Get().TestRecovery();
        if(recovered)std::ofstream("smoke-qol10.txt")
            <<"VE-QOL-10 interruption, fallback, no valid candidate, original bytes and legacy scene passed\n";
        std::ofstream(recovered?"smoke-recovery.txt":"smoke-errors.txt",std::ios::app)<<"Autosave, blocked write, rotation, reopen, missing asset resolver, legacy and corrupt scene: "<<recovered<<std::endl;
        Landscape::Smoke(*Locator::GetSceneManagerService()->GetActiveGameScene());
        Shelf::Smoke(*Locator::GetSceneManagerService()->GetActiveGameScene());
        bool passed = CheckTransformHistory(*GetUI<InspectorUI>());
        const auto liveBefore=GameObject::LiveCount();
        if(!CheckLargeHistory() || GameObject::LiveCount()!=liveBefore){
            std::ofstream("smoke-errors.txt",std::ios::app)<<"History stress failed"<<std::endl;
            passed=false;
        }
        std::ofstream("smoke-lifetimes.txt")<<"GameObjects before="<<liveBefore<<" after="<<GameObject::LiveCount()<<std::endl;
        {
            using namespace DirectX;
            Scene sample;
            auto& root=*new GameObject("root");
            auto& child=*new GameObject("child");
            sample.AddGameObject(&root);sample.AddGameObject(&child);
            auto* parent=root.GetComponent<TransformComponent>();
            auto* local=child.GetComponent<TransformComponent>();
            parent->Translate(2,3,4);parent->Scale(2,2,2);parent->Rotate(15,35,20);
            local->Translate(7,8,9);
            auto* panel=GetUI<InspectorUI>();
            panel->History().Bind(&sample);
            panel->SetHighlightedGameObject(&child);
            passed=passed && panel->Attach(&root) && !root.Reparent(&child) && !child.Reparent(&child);
            auto nearPosition=[&](float x){return XMVector3NearEqual(local->WorldNow().r[3],XMVectorSet(x,8,9,1),XMVectorReplicate(.001f));};
            passed=passed && nearPosition(7);
            parent->Translate(3,3,4);
            panel->History().Commit();
            passed=passed && nearPosition(8);
            panel->Restore(false); panel->Restore(false);
            passed=passed && !child.Parent() && nearPosition(7);
            panel->Restore(true); panel->Restore(true);
            passed=passed && child.Parent()==&root && nearPosition(8) && child.Reparent(nullptr) && nearPosition(8);
            panel->History().Commit();
            panel->SetHighlightedGameObject(&root);
            panel->Select(&child,true);
            panel->RecordTransform();
            panel->MoveGroup({9,8,9});
            passed=passed && nearPosition(9) && std::abs(parent->GetPosition().x-4.f)<.001f;
            panel->Restore(false);
            passed=passed && nearPosition(8) && parent->GetPosition().x==3;
            panel->SetHighlightedGameObject(nullptr);
            auto* world=Locator::GetSceneManagerService()->GetActiveGameScene();
            auto& timeline=panel->History();
            timeline.Bind(world);
            passed=passed && !timeline.Can(false);
            auto* barrier=world->GetObjectByName("Barrier 1");
            auto* track=world->GetObjectByName("Track");
            passed=passed && barrier && track && barrier->Reparent(track);
            if(track){track->customPivot=true;track->editorPivot={0,1.25f,0};}
            if(passed){
                barrier->GetComponent<RenderComponent>()->SetCanRenderComponent(false);
                // Simulate older clipboard data with no renderer key. The model
                // should use its default even though its source is disabled.
                SceneSerializer serializer;
                auto legacy=serializer.CopyBranch(*world,barrier);
                const auto key=legacy.find("RenderComponent:");
                if(key==std::string::npos)passed=false;
                else{
                    legacy.replace(key,15,"LegacyRenderer");
                    Scene scratch;
                    auto* pasted=serializer.PasteBranch(scratch,legacy);
                    passed=pasted && pasted->GetComponent<RenderComponent>()->GetCanRenderComponent();
                }
            }
            const auto beforeCopy=world->GetObjects().size();
            auto* branch=passed?SceneSerializer{}.DuplicateBranch(*world,track):nullptr;
            if(branch){
                passed=passed && branch->customPivot && branch->editorPivot.y==1.25f;
                timeline.Commit();
                auto* mat=dynamic_cast<Material_Basic*>(barrier->GetComponent<ModelComponent>()->GetMaterial());
                const auto before=mat->GetSurface().opacity;
                mat->SetOpacity(.45f);timeline.Commit();
                timeline.Restore(false);
                passed=passed && mat->GetSurface().opacity==before;
                timeline.Restore(false);
                passed=passed && world->GetObjects().size()==beforeCopy &&
                    std::find(world->GetObjects().begin(),world->GetObjects().end(),branch)==world->GetObjects().end();
                timeline.Restore(true);
                GameObject* childCopy=nullptr;
                for(auto* obj:world->GetObjects())
                    if(obj->Parent()==branch && obj->GetComponent<NameComponent>()->GetName().find("Barrier 1 copy ")==0)
                        childCopy=obj;
                const bool visibility=CheckMeshEdit(*panel,track,barrier,childCopy);
                std::ofstream(visibility?"smoke-visibility.txt":"smoke-errors.txt",std::ios::app)
                    <<"Disabled duplicate, mixed edit, locks, isolation, undo/redo: "<<visibility<<std::endl;
                passed=passed && visibility;
                branch->hidden=true;
                branch->folder="Smoke copies";
                bool linked=false;
                for(auto* item:world->GetObjects())if(item->Parent()==branch && item->Hidden() && item->ObjectId()!=barrier->ObjectId())linked=true;
                passed=passed && linked;
            }else passed=false;
            std::ofstream(passed?"smoke-parent.txt":"smoke-errors.txt",std::ios::app)<<"Parent, cycle, detach, history, branch copy: "<<passed<<std::endl;
        }
        std::ofstream(passed ? "smoke-history.txt" : "smoke-errors.txt",std::ios::app)
            << "Global history, delete/restore, camera, light registry, lighting, material and clipboard: " << (passed ? "pass" : "failure") << std::endl;
    }
    if(GetEnvironmentVariableA("VANAHEIM_SMOKE",nullptr,0))
    {
        static std::string sourceBefore;
        static unsigned liveBeforePlay=0;
        if(ImGui::GetFrameCount()==7){
            TestPlay();
            sourceBefore=ReadPlayFixture();
            liveBeforePlay=GameObject::LiveCount();
            RequestPlay();
        }
        if(ImGui::GetFrameCount()==9){
            auto* doc=Locator::GetSceneManagerService()->GetActiveGameScene();
            const auto selected=GetUI<InspectorUI>()->GetHighlightedCameraGameobject();
            const bool valid=selected && selected==doc->GetObjectByName("Barrier 1") &&
                !sourceBefore.empty() && sourceBefore==ReadPlayFixture() &&
                GameObject::LiveCount()==liveBeforePlay && GetFileAttributesA("smoke-play.bmp")!=INVALID_FILE_ATTRIBUTES;
            std::ofstream(valid?"smoke-play.txt":"smoke-errors.txt",std::ios::app)
                <<"Full scene after Stop, selection, identical source, liveBefore="<<liveBeforePlay
                <<" liveAfter="<<GameObject::LiveCount()<<" pass="<<valid<<std::endl;
            sourceBefore.clear();
        }
        if(ImGui::GetFrameCount()==6 && FAILED(Locator::GetGraphicsService()->CaptureWire()))
            std::ofstream("smoke-errors.txt",std::ios::app)<<"Wireframe capture failed"<<std::endl;
        if(ImGui::GetFrameCount()==10)
        {
            using namespace DirectX;
            auto* camera=Locator::GetSceneCameraService();
            const auto viewProjection=XMLoadFloat4x4(&camera->GetViewProjection());
            const auto point=XMVector3TransformCoord(XMVectorSet(-2.45f,1.14f,-10,1),viewProjection);
            auto* graphics=Locator::GetGraphicsService();
            auto* hit=graphics->Pick(.5f+.5f*XMVectorGetX(point),.5f-.5f*XMVectorGetY(point));
            const auto box=graphics->PickRect(0,0,1,1);
            XMFLOAT3 surface{},vertex{};
            auto* mesh=hit && hit->GetComponent<ModelComponent>()?hit->GetComponent<ModelComponent>()->GetMesh():nullptr;
            const auto eye=XMLoadFloat3(&Locator::GetSceneManagerService()->GetActiveGameScene()->GetSceneCamera()->GetComponent<TransformComponent>()->GetPosition());
            const auto ray=XMVector3Normalize(XMVectorSubtract(XMVectorSet(-2.45f,1.14f,-10,1),eye));
            const bool spatial=mesh && mesh->SurfaceHit(hit->GetComponent<TransformComponent>()->WorldNow(),eye,ray,false,surface)
                && mesh->SurfaceHit(hit->GetComponent<TransformComponent>()->WorldNow(),eye,ray,true,vertex);
            const bool valid=spatial && box.size()>3 && std::find(box.begin(),box.end(),hit)!=box.end() && SUCCEEDED(graphics->CaptureNormals()) && hit && hit->Parent() && hit->Parent()->GetComponent<NameComponent>()->GetName()=="Track" && hit->GetComponent<NameComponent>()->GetName()=="Barrier 1" &&
                !graphics->Pick(-.1f,.5f) && !graphics->Pick(1.f,.5f);
            std::ofstream(valid?"smoke-pick.txt":"smoke-errors.txt",std::ios::app)<<"Projected barrier pick: "<<valid<<std::endl;
            if(valid) GetUI<InspectorUI>()->SetHighlightedGameObject(hit);
        }
        if(ImGui::GetFrameCount()==11 && FAILED(Locator::GetGraphicsService()->CaptureSelection()))
            std::ofstream("smoke-errors.txt",std::ios::app)<<"Selection capture failed"<<std::endl;
    }
    if(ControlHelp::Smoke() && ImGui::GetFrameCount()==16)
        GetUI<InspectorUI>()->SetHighlightedGameObject(Locator::GetSceneManagerService()->GetActiveGameScene()->GetObjectByName("Barrier 1"));
    for (UI* pUI : m_pUIs)
        pUI->ShowWindow();


    auto* scene = Locator::GetSceneManagerService()->GetActiveGameScene();
    if (ImGui::Begin("Lighting") && scene)
    {
        if (ImGui::CollapsingHeader("Landscape")) Landscape::Draw(*scene);
        if (ImGui::CollapsingHeader("Asset sources")) Shelf::Draw();
        ImGui::TextDisabled("ENVIRONMENT");
        ImGui::PushItemWidth(-108.f);
        {
            auto light = scene->GetLighting();
            if (ImGui::TreeNode("Weather"))
            {
                if(ImGui::Button("Clear")) { light.fogDensity=.002f; light.clouds=.15f; light.intensity=2.2f; }
                ImGui::SameLine();
                if(ImGui::Button("Overcast")) { light.fogDensity=.012f; light.clouds=1; light.intensity=.78f; }
                ImGui::SameLine();
                if(ImGui::Button("Mist")) { light.fogDensity=.036f; light.clouds=.85f; light.intensity=.6f; }
                ImGui::TreePop();
            }
            float sun[3]={light.direction[0],light.direction[1],light.direction[2]};
            if (ImGui::SliderFloat3("Toward sun",sun,-1.f,1.f,"%.2f",ImGuiSliderFlags_AlwaysClamp) &&
                sun[0]*sun[0]+sun[1]*sun[1]+sun[2]*sun[2]>1.e-6f)
                std::copy(sun,sun+3,light.direction);
            ImGui::SliderFloat("Sun intensity", &light.intensity, 0.0f, 8.0f);
            ImGui::SliderFloat("Sky fill", &light.skyFill, 0.f, 2.f, "%.2f", ImGuiSliderFlags_AlwaysClamp);
            if (ImGui::TreeNode("Shadow settings"))
            {
                ImGui::DragFloat3("Center",light.shadowCenter,.1f);
                ImGui::DragFloat("Radius",&light.shadowRadius,.25f,1.f,10000.f,"%.1f",ImGuiSliderFlags_AlwaysClamp);
                ImGui::SliderFloat("Softness",&light.shadowSoftness,0.f,2.f,"%.2f",ImGuiSliderFlags_AlwaysClamp);
                ImGui::SliderFloat("Depth bias",&light.shadowBias,0.f,.005f,"%.5f",ImGuiSliderFlags_AlwaysClamp);
                ImGui::TextWrapped("Shadow cascades view shows near in green and far in orange. Black is outside coverage.");
                ImGui::TreePop();
            }
            ImGui::ColorEdit3("Sun color", light.color);
            ImGui::ColorEdit3("Ambient", light.ambient);
            ImGui::SliderFloat("Sky reflections", &light.environment, 0.f, 4.f);
            ImGui::SliderFloat("Exposure", &light.exposure, 0.1f, 4.0f);
            ImGui::SliderFloat("Fog density", &light.fogDensity, 0.0f, 0.05f, "%.4f");
            ImGui::ColorEdit3("Fog / horizon", light.fogColor);
            ImGui::ColorEdit3("Sky zenith", light.skyZenith);
            if (ImGui::TreeNode("Post processing"))
            {
                ImGui::SliderFloat("Contact occlusion", &light.occlusion, 0.f, 2.f);
                ImGui::SliderFloat("Bloom", &light.bloom, 0.f, .6f);
                ImGui::SliderFloat("Saturation", &light.saturation, 0.f, 2.f);
                ImGui::SliderFloat("Contrast", &light.contrast, .5f, 1.5f);
                ImGui::SliderFloat("Cloud cover", &light.clouds, 0.f, 1.f);
                ImGui::SliderFloat("Edge smoothing", &light.antiAlias, 0.f, 1.f);
                ImGui::TreePop();
            }
            if (ImGui::TreeNode("Local lights"))
            {
                static int selected = 0;
                ImGui::SliderInt("Slot", &selected, 0, LightingSettings::Capacity - 1);
                selected = (std::max)(0, (std::min)(selected, LightingSettings::Capacity-1));
                auto& lamp = light.lights[selected];
                ImGui::DragFloat3("Position", lamp.position, .05f);
                ImGui::ColorEdit3("Tint", lamp.color);
                ImGui::SliderFloat("Power", &lamp.intensity, 0.f, 500.f);
                ImGui::SliderFloat("Radius", &lamp.radius, .1f, 60.f);
                bool spot = lamp.coneCosine >= 0;
                if (ImGui::Checkbox("Spotlight", &spot)) lamp.coneCosine = spot ? .7f : -1.f;
                if (spot)
                {
                    ImGui::SliderFloat3("Direction", lamp.direction, -1.f, 1.f);
                    ImGui::SliderFloat("Cone cosine", &lamp.coneCosine, 0.f, .98f);
                }
                ImGui::TreePop();
            }
            scene->SetLighting(light);
            bool shadows = scene->AreShadowsEnabled();
            if (ImGui::Checkbox("Directional shadows", &shadows)) scene->EnableShadows(shadows);
        }
        ImGui::PopItemWidth();
    }
    ImGui::End();
    const bool exportFixture=BoundProfilerExport::Fixture();
    if(exportFixture && ImGui::GetFrameCount()>=10 && ImGui::GetFrameCount()<=13)
        ImGui::SetNextWindowFocus();
    if (ImGui::Begin("Performance") && scene)
    {
        auto* graphics = Locator::GetGraphicsService();
        auto& frames=graphics->profiler.history;
        ImGui::Text("%.1f FPS    /    %u live objects",ImGui::GetIO().Framerate,GameObject::LiveCount());
        ProfilerUI::Metrics(frames);
        ImGui::Checkbox("Profiler overlay (F8)",&m_showProfiler);
        const bool exportClicked=ImGui::Button("Export CSV");
        const bool exportFixtureRequest=exportFixture && (ImGui::GetFrameCount()==12 || ImGui::GetFrameCount()==13);
        if(exportClicked || exportFixtureRequest) {
            if(BoundProfilerExport::Enabled())
                m_profileNotice=BoundProfilerExport::Save(frames, graphics->GetDevice(),
                    graphics->InitialDx11Request(), graphics->Dx11FallbackAttempted(), graphics->Dx11DeviceCreated())?
                    "Saved sealed profiler-export folder":"Bound profiler export failed; no sealed report";
            else
                m_profileNotice=frames.Save("frame-profile.csv")?"Saved frame-profile.csv":"No frames or write failed";
        }
        ImGui::SameLine();
        if(ImGui::Button("Clear history")){
            frames.Clear();
            m_profileNotice=nullptr;
        }
        if(m_profileNotice)ImGui::TextWrapped("%s",m_profileNotice);
        ImGui::Separator();
        ImGui::Text("%u culled | Sky probe  %s",scene->Culled(), scene->GetEnvironmentStatus()==S_OK ? "ready" :
            (scene->GetEnvironmentStatus()==S_FALSE ? "off" : "unavailable"));
        ImGui::Text("%u draws    %llu indices    %u shadow draws", graphics->GetDrawCalls(),
            graphics->GetSubmittedIndices(),scene->GetShadowDraws());
        ImGui::TextDisabled("DX11    HDR    Shadows %s    Present 0x%08lX",
            scene->GetShadowStatus()==S_OK ? "ready" : (scene->AreShadowsEnabled()?"unavailable":"off"),
            static_cast<unsigned long>(graphics->GetLastPresentStatus()));
    }
    ImGui::End();
    if (m_focusViewport && ImGui::FindWindowByName("Viewport"))
    {
        if(ImGui::FindWindowByName("ContentBrowser"))ImGui::SetWindowFocus("ContentBrowser");
        if(ImGui::FindWindowByName("Inspector"))ImGui::SetWindowFocus("Inspector");
        ImGui::SetWindowFocus("Viewport");
        m_focusViewport = false;
    }
}
void Vanir::Postrender()
{
    if(!m_play){
        auto& history=GetUI<InspectorUI>()->History();
        history.Bind(Locator::GetSceneManagerService()->GetActiveGameScene());
        history.Observe();
        SyncPanels(false);
        EditorSession::Get().Tick();
        CloseDockSpace();
    }

    if(Shortcuts::blocked!=ImGui::GetFrameCount() && Shortcuts::capture<0 && !ImGui::GetIO().WantTextInput && ImGui::IsKeyPressed(ImGuiKey_F8,false))
        m_showProfiler=!m_showProfiler;
    const int frame=ImGui::GetFrameCount();
    const bool capture=frame>=12 && frame<=15 && GetEnvironmentVariableA("VANAHEIM_SMOKE",nullptr,0);
    auto* graphics=Locator::GetGraphicsService();
    const bool visible=(capture || m_showProfiler) && ProfilerUI::Overlay(graphics->profiler.history,capture);
    ImGui::Render();
    ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
    if(ControlHelp::Smoke() && (frame==2 || frame==3 || (frame>=10 && frame<=15))){
        const auto file="smoke-ui01-"+std::to_string(frame)+".bmp";
        if(FAILED(graphics->CaptureSmokeFrame(file.c_str())))
            std::ofstream("smoke-errors.txt",std::ios::app)<<"UI capture failed "<<frame<<std::endl;
    }
    if(ControlHelp::Smoke() && frame>=177 && frame<=181){
        const auto file="smoke-qol23-"+std::to_string(frame)+".bmp";
        if(FAILED(graphics->CaptureSmokeFrame(file.c_str())))
            std::ofstream("smoke-errors.txt",std::ios::app)<<"Audio capture failed "<<frame<<std::endl;
    }
    if(ControlHelp::Smoke() && (frame==158 || frame==160 || frame==161 || frame==164 ||
                                frame==166 || frame==168 || frame==169 || frame==171 || frame==173)){
        const auto file="smoke-qol07-"+std::to_string(frame)+".bmp";
        if(FAILED(graphics->CaptureSmokeFrame(file.c_str())))
            std::ofstream("smoke-errors.txt",std::ios::app)<<"Live inspector capture failed "<<frame<<std::endl;
    }
    if(ControlHelp::Smoke() && (frame==140 || frame==141 || frame==143 || frame==146 || frame==148 ||
                              frame==150 || frame==152 || frame==153 || frame==154 || frame==155)){
        const auto file=std::string(frame<150?"smoke-qol08-":"smoke-qol06-")+std::to_string(frame)+".bmp";
        if(FAILED(graphics->CaptureSmokeFrame(file.c_str())))
            std::ofstream("smoke-errors.txt",std::ios::app)<<"Browser/brush capture failed "<<frame<<std::endl;
    }
    if(ControlHelp::Smoke() && (frame==14 || frame==132 || frame==135 || frame==138)){
        const auto file="smoke-add-object-"+std::to_string(frame)+".bmp";
        if(FAILED(graphics->CaptureSmokeFrame(file.c_str())))
            std::ofstream("smoke-errors.txt",std::ios::app)<<"Add Object capture failed "<<frame<<std::endl;
    }
    if(ControlHelp::Smoke() && frame>=38 && frame<=42){
        const auto file="smoke-qol09-"+std::to_string(frame)+".bmp";
        if(FAILED(graphics->CaptureSmokeFrame(file.c_str())))
            std::ofstream("smoke-errors.txt",std::ios::app)<<"VE-QOL-09 capture failed "<<frame<<std::endl;
    }
    if(ControlHelp::Smoke() && frame>=43 && frame<=48){
        const auto file="smoke-qol01-"+std::to_string(frame)+".bmp";
        if(FAILED(graphics->CaptureSmokeFrame(file.c_str())))
            std::ofstream("smoke-errors.txt",std::ios::app)<<"VE-QOL-01 capture failed "<<frame<<std::endl;
    }
    if(ControlHelp::Smoke() && frame>=49 && frame<=52){
        const auto file="smoke-qol02-"+std::to_string(frame)+".bmp";
        if(FAILED(graphics->CaptureSmokeFrame(file.c_str())))
            std::ofstream("smoke-errors.txt",std::ios::app)<<"VE-QOL-02 capture failed "<<frame<<std::endl;
    }
    if(ControlHelp::Smoke() && frame>=53 && frame<=59){
        const auto file="smoke-qol04-"+std::to_string(frame)+".bmp";
        if(FAILED(graphics->CaptureSmokeFrame(file.c_str())))
            std::ofstream("smoke-errors.txt",std::ios::app)<<"VE-QOL-04 capture failed "<<frame<<std::endl;
    }
    if(ControlHelp::Smoke() && frame>=76 && frame<=79){
        const auto file="smoke-qol03-"+std::to_string(frame)+".bmp";
        if(FAILED(graphics->CaptureSmokeFrame(file.c_str())))
            std::ofstream("smoke-errors.txt",std::ios::app)<<"VE-QOL-03 capture failed "<<frame<<std::endl;
    }
    if(ControlHelp::Smoke() && frame>=80 && frame<=83){
        const auto file="smoke-qol15-"+std::to_string(frame)+".bmp";
        if(FAILED(graphics->CaptureSmokeFrame(file.c_str())))
            std::ofstream("smoke-errors.txt",std::ios::app)<<"VE-QOL-15 capture failed "<<frame<<std::endl;
    }
    if(ControlHelp::Smoke() && frame>=84 && frame<=87){
        const auto file="smoke-qol16-"+std::to_string(frame)+".bmp";
        if(FAILED(graphics->CaptureSmokeFrame(file.c_str())))
            std::ofstream("smoke-errors.txt",std::ios::app)<<"VE-QOL-16 capture failed "<<frame<<std::endl;
    }
    if(ControlHelp::Smoke() && frame>=88 && frame<=91){
        const auto file="smoke-qol17-"+std::to_string(frame)+".bmp";
        if(FAILED(graphics->CaptureSmokeFrame(file.c_str())))
            std::ofstream("smoke-errors.txt",std::ios::app)<<"VE-QOL-17 capture failed "<<frame<<std::endl;
    }
    if(ControlHelp::Smoke() && frame>=92 && frame<=95){
        const auto file="smoke-qol18-"+std::to_string(frame)+".bmp";
        if(FAILED(graphics->CaptureSmokeFrame(file.c_str())))
            std::ofstream("smoke-errors.txt",std::ios::app)<<"VE-QOL-18 capture failed "<<frame<<std::endl;
    }
    if(ControlHelp::Smoke() && frame>=96 && frame<=99){
        const auto file="smoke-qol19-"+std::to_string(frame)+".bmp";
        if(FAILED(graphics->CaptureSmokeFrame(file.c_str())))
            std::ofstream("smoke-errors.txt",std::ios::app)<<"VE-QOL-19 capture failed "<<frame<<std::endl;
    }
    if(ControlHelp::Smoke() && frame>=122 && frame<=130){
        const auto file="smoke-qol05-"+std::to_string(frame)+".bmp";
        if(FAILED(graphics->CaptureSmokeFrame(file.c_str())))
            std::ofstream("smoke-errors.txt",std::ios::app)<<"Prefab capture failed "<<frame<<std::endl;
    }
    if(ControlHelp::Smoke() && frame>=105 && frame<=121 && (frame<110 || frame%2==1)){
        const auto file=std::string(frame<110?"smoke-qol13-":"smoke-qol20-")+std::to_string(frame)+".bmp";
        if(FAILED(graphics->CaptureSmokeFrame(file.c_str())))
            std::ofstream("smoke-errors.txt",std::ios::app)<<"Workspace capture failed "<<frame<<std::endl;
    }
    if(ControlHelp::Smoke() && frame>=100 && frame<=104){
        const auto file="smoke-qol14-"+std::to_string(frame)+".bmp";
        if(FAILED(graphics->CaptureSmokeFrame(file.c_str())))
            std::ofstream("smoke-errors.txt",std::ios::app)<<"VE-QOL-14 capture failed "<<frame<<std::endl;
    }
    if(ControlHelp::Smoke() && frame>=69 && frame<=75){
        const auto file="smoke-qol12-"+std::to_string(frame)+".bmp";
        if(FAILED(graphics->CaptureSmokeFrame(file.c_str())))
            std::ofstream("smoke-errors.txt",std::ios::app)<<"VE-QOL-12 capture failed "<<frame<<std::endl;
        if(frame==75 && !GetUI<InspectorUI>()->History().show)
            std::ofstream("smoke-errors.txt",std::ios::app)<<"VE-QOL-12 History did not open"<<std::endl;
    }
    if(ControlHelp::Smoke() && frame>=65 && frame<=68){
        const auto file="smoke-qol10-"+std::to_string(frame)+".bmp";
        if(FAILED(graphics->CaptureSmokeFrame(file.c_str())))
            std::ofstream("smoke-errors.txt",std::ios::app)<<"VE-QOL-10 capture failed "<<frame<<std::endl;
    }
    if(ControlHelp::Smoke() && frame>=60 && frame<=64){
        const auto file="smoke-qol11-"+std::to_string(frame)+".bmp";
        if(FAILED(graphics->CaptureSmokeFrame(file.c_str())))
            std::ofstream("smoke-errors.txt",std::ios::app)<<"VE-QOL-11 capture failed "<<frame<<std::endl;
    }
    if(ControlHelp::Smoke() && frame>=34 && frame<=37){
        const auto file="smoke-ui07-"+std::to_string(frame)+".bmp";
        if(FAILED(graphics->CaptureSmokeFrame(file.c_str())))
            std::ofstream("smoke-errors.txt",std::ios::app)<<"Example capture failed "<<frame<<std::endl;
    }
    if(ControlHelp::Smoke() && frame>=27 && frame<=33){
        const auto file=std::string(frame<30?"smoke-ui05-":"smoke-ui06-")+std::to_string(frame)+".bmp";
        if(FAILED(graphics->CaptureSmokeFrame(file.c_str())))
            std::ofstream("smoke-errors.txt",std::ios::app)<<"Blockout capture failed "<<frame<<std::endl;
        if(frame>=30){
            const bool valid=CameraTools::rendered && CameraTools::gameFrame==(frame==33);
            std::ofstream(valid?"smoke-ui06.txt":"smoke-errors.txt",std::ios::app)
                <<frame<<" preview="<<CameraTools::rendered<<" game="<<CameraTools::gameFrame<<std::endl;
        }
    }
    if(ControlHelp::Smoke() && frame>=24 && frame<=26){
        const auto file="smoke-ui02-"+std::to_string(frame)+".bmp";
        if(FAILED(graphics->CaptureSmokeFrame(file.c_str())))
            std::ofstream("smoke-errors.txt",std::ios::app)<<"Layout capture failed "<<frame<<std::endl;
    }
    if(ControlHelp::Smoke() && frame>=17 && frame<=23){
        const auto file=std::string(frame<=20?"smoke-ui03-":"smoke-ui04-")+std::to_string(frame)+".bmp";
        if(FAILED(graphics->CaptureSmokeFrame(file.c_str())))
            std::ofstream("smoke-errors.txt",std::ios::app)<<"Component capture failed "<<frame<<std::endl;
    }
    // Read the composed backbuffer before Present, including the profiler itself.
    if(capture && (!visible || FAILED(graphics->CaptureProfile(static_cast<unsigned>(frame)))))
        std::ofstream("smoke-errors.txt",std::ios::app)<<"Profiler capture failed on frame "<<frame<<std::endl;

    // Update and Render additional Platform Windows
    ImGuiIO& io = ImGui::GetIO();
    if (io.ConfigFlags & ImGuiConfigFlags_ViewportsEnable)
    {
        ImGui::UpdatePlatformWindows();
        ImGui::RenderPlatformWindowsDefault();
    }
}

void Vanir::InitializeImGui(Window* pWindow, Graphics* pGraphics)
{
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO(); (void)io;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;       // Enable Keyboard Controls
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;           // Enable Docking
    if (!GetEnvironmentVariableA("VANAHEIM_SMOKE", nullptr, 0))
        io.ConfigFlags |= ImGuiConfigFlags_ViewportsEnable; // Keep CI on a single window.

    io.ConfigViewportsNoDecoration = true;
    io.ConfigWindowsMoveFromTitleBarOnly = true;

    if (!ImGui_ImplWin32_Init(pWindow->GetWindowHandle()))
        LOG(ErrorLevel::LOG_ERROR, "UIManager::UIManager >> ImGui_ImplWin32_Init << failed");

    if (!ImGui_ImplDX11_Init(pGraphics->GetDevice(), pGraphics->GetDeviceContext()))
        LOG(ErrorLevel::LOG_ERROR, "UIManager::UIManager >> ImGui_ImplDX11_Init << failed");

    const float dpi=(std::max)(1.f,(std::min)(2.f,ImGui_ImplWin32_GetDpiScaleForHwnd(pWindow->GetWindowHandle())));
    io.Fonts->AddFontFromFileTTF("../VanaheimEngine/Resources/Fonts/Roboto/Roboto-Bold.ttf", 15.f*dpi);
    io.FontDefault = io.Fonts->AddFontFromFileTTF("../VanaheimEngine/Resources/Fonts/Roboto/Roboto-Regular.ttf", 15.f*dpi);
    ImGui::StyleColorsDark();
    SetThemeColors();
    ImGui::GetStyle().ScaleAllSizes(dpi);

    // When viewports are enabled we tweak WindowRounding/WindowBg so platform windows can look identical to regular ones.
    ImGuiStyle& style = ImGui::GetStyle();
    if (io.ConfigFlags & ImGuiConfigFlags_ViewportsEnable)
    {
        style.WindowRounding = 0.0f;
        style.Colors[ImGuiCol_WindowBg].w = 1.0f;
    }

    m_pMainViewport = ImGui::GetMainViewport();
}
void Vanir::InitializeUIs()
{
    for (UI* pUI : m_pUIs)
        pUI->Initialize(*this);
}
void Vanir::ShutdownImGui()
{
    ImGui_ImplDX11_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();
}

void Vanir::OpenDockSpace()
{
    // TitlebarUI submits the file and edit menus once inside the custom title bar.
    InitDockSpace(true);
}
void Vanir::InitDockSpace(const bool drawCustomTitleBar)
{
    // We are using the ImGuiWindowFlags_NoDocking flag to make the parent window not dockable into,
    // because it would be confusing to have two docking targets within each others.
    ImGui::SetNextWindowPos(m_pMainViewport->WorkPos);
    ImGui::SetNextWindowSize(m_pMainViewport->WorkSize);
    ImGui::SetNextWindowViewport(m_pMainViewport->ID);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGuiWindowFlags window_flags{};
    window_flags |= ImGuiWindowFlags_NoDocking;
    window_flags |= ImGuiWindowFlags_NoTitleBar;
    window_flags |= ImGuiWindowFlags_NoCollapse;
    window_flags |= ImGuiWindowFlags_NoResize;
    window_flags |= ImGuiWindowFlags_NoMove;
    window_flags |= ImGuiWindowFlags_NoBringToFrontOnFocus;
    window_flags |= ImGuiWindowFlags_NoNavFocus;
    window_flags |= ImGuiWindowFlags_NoScrollbar;
    window_flags |= ImGuiWindowFlags_NoScrollWithMouse;

    if (!(drawCustomTitleBar) && true)
        window_flags |= ImGuiWindowFlags_MenuBar;

    const bool isMaximized = true;

    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, isMaximized ? ImVec2(6.0f, 6.0f) : ImVec2(1.0f, 1.0f));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 3.0f);
            ImGui::PushStyleColor(ImGuiCol_MenuBarBg, ImVec4{ 0.0f, 0.0f, 0.0f, 0.0f });
            ImGui::Begin("DockSpace", nullptr, window_flags);
            ImGui::PopStyleColor(); // MenuBarBg
        ImGui::PopStyleVar(2);
    ImGui::PopStyleVar(2);

    if (drawCustomTitleBar)
    {
        float titleBarHeight{};
        m_pTitlebarUI->Render(drawCustomTitleBar, titleBarHeight, m_pMenubarUI);
        ImGui::SetCursorPosY(titleBarHeight);
    }
    
    const bool resetLayout=m_pMenubarUI->Toolbar();
    EditorSession::Get().DrawTabs();
    // Submit the DockSpace
    ImGuiStyle& style = ImGui::GetStyle();
    const float minWinSizeX{ style.WindowMinSize.x };
    style.WindowMinSize.x = 8.f*ImGui::GetFontSize();

    ImGuiIO& io = ImGui::GetIO();
    if (io.ConfigFlags & ImGuiConfigFlags_DockingEnable)
    {
        ImGuiID dockspace_id = ImGui::GetID("MyDockSpace");
        if(resetLayout || Shortcuts::Hit(Shortcuts::ResetLayout))
        {
            editorLayout={};
            SyncPanels(true);
            ImGui::DockBuilderRemoveNode(dockspace_id);
        }
        if (!ImGui::DockBuilderGetNode(dockspace_id))
        {
            const auto room = ImGui::GetContentRegionAvail();
            ImGui::DockBuilderAddNode(dockspace_id, ImGuiDockNodeFlags_DockSpace);
            ImGui::DockBuilderSetNodeSize(dockspace_id, room);
            ImGuiID canvas=dockspace_id, right=0, bottom=0, outliner=0;
            const bool compact=room.x<1200;
            ImGui::DockBuilderSplitNode(canvas, ImGuiDir_Right, compact?.285f:.235f, &right, &canvas);
            ImGui::DockBuilderSplitNode(right, ImGuiDir_Up, compact?.36f:.38f, &outliner, &right);
            ImGui::DockBuilderSplitNode(canvas, ImGuiDir_Down, compact?.235f:.24f, &bottom, &canvas);
            ImGui::DockBuilderDockWindow("Hierarchy",outliner);
            ImGui::DockBuilderDockWindow("Viewport",canvas);
            ImGui::DockBuilderDockWindow("CameraViewport",canvas);
            ImGui::DockBuilderDockWindow("Inspector",right);
            ImGui::DockBuilderDockWindow("Lighting",right);
            ImGui::DockBuilderDockWindow("ContentBrowser",bottom);
            ImGui::DockBuilderDockWindow("Performance",bottom);
            ImGui::DockBuilderDockWindow("Console",bottom);
            ImGui::DockBuilderFinish(dockspace_id);
            m_focusViewport = true;
        }
        if(ControlHelp::Smoke()){
            const int n=ImGui::GetFrameCount();
            auto& session=EditorSession::Get();
            auto* root=ImGui::DockBuilderGetNode(dockspace_id);
            auto check=[n](bool ok,const char* label){
                std::ofstream(ok?"smoke-qol13.txt":"smoke-errors.txt",std::ios::app)
                    <<"VE-QOL-13 "<<n<<" "<<label<<" "<<ok<<std::endl;
            };
            if(n==105 && root && root->IsSplitNode()){
                auto* side=root->ChildNodes[1];
                auto* target=side->IsSplitNode()?side->ChildNodes[0]:side;
                ImGui::DockBuilderDockWindow("Console",target->ID);
                ImGui::DockBuilderFinish(dockspace_id);
                ImGui::SetWindowFocus("Console");
            }
            if(n==106){
                auto* console=ImGui::FindWindowByName("Console");
                auto* tree=ImGui::FindWindowByName("Hierarchy");
                check(console && tree && console->DockId && console->DockId==tree->DockId &&
                      session.SaveLayout(3,"Inspector review"),"dock and save");
            }
            if(n==107)session.pendingLayout=3;
            if(n==109){
                auto* console=ImGui::FindWindowByName("Console");
                auto* tree=ImGui::FindWindowByName("Hierarchy");
                check(console && tree && console->DockId && console->DockId==tree->DockId &&
                      session.layoutStatus=="Loaded Inspector review","restore dock assignment");
            }
        }
        auto room=ImGui::GetContentRegionAvail();
        if(ControlHelp::Smoke() && (ImGui::GetFrameCount()==107 || ImGui::GetFrameCount()==108)){
            room.x=ImFloor(room.x*.74f);
            room.y=ImFloor(room.y*.8f);
        }
        DockWorkspace::Fit(dockspace_id,room);
        ImGui::DockSpace(dockspace_id,room);

    }
    style.WindowMinSize.x = minWinSizeX;
}
void Vanir::CloseDockSpace()
{
    ImGui::End();
}

void Vanir::SetThemeColors()
{
    auto& style=ImGui::GetStyle();
    style.FramePadding={6,4};
    style.ItemSpacing={5,4};
    style.WindowPadding={8,7};
    style.ScrollbarSize=11;
    style.FrameRounding=3;
    style.GrabRounding=3;
    style.TabRounding=3;
    auto* colors=style.Colors;
    const ImVec4 ink{.064f,.069f,.079f,1}, panel{.109f,.119f,.134f,1};
    const ImVec4 field{.16f,.176f,.197f,1}, hover{.19f,.29f,.42f,1};
    const ImVec4 active{.105f,.325f,.575f,1}, accent{.24f,.61f,.99f,1};
    colors[ImGuiCol_WindowBg]=panel;
    colors[ImGuiCol_Text]={.86f,.90f,.93f,1};
    colors[ImGuiCol_TextDisabled]={.57f,.65f,.73f,1};
    colors[ImGuiCol_Border]=colors[ImGuiCol_Separator]=field;
    colors[ImGuiCol_Header]=colors[ImGuiCol_FrameBg]=colors[ImGuiCol_Button]=field;
    colors[ImGuiCol_HeaderHovered]=colors[ImGuiCol_ButtonHovered]=colors[ImGuiCol_FrameBgHovered]=hover;
    colors[ImGuiCol_HeaderActive]=colors[ImGuiCol_ButtonActive]=colors[ImGuiCol_FrameBgActive]=active;
    colors[ImGuiCol_Tab]=colors[ImGuiCol_TabUnfocused]=ink;
    colors[ImGuiCol_TabHovered]=hover;
    colors[ImGuiCol_TabActive]=colors[ImGuiCol_TabUnfocusedActive]=active;
    colors[ImGuiCol_TitleBg]=colors[ImGuiCol_TitleBgActive]=colors[ImGuiCol_TitleBgCollapsed]=ink;
    colors[ImGuiCol_SliderGrab]=colors[ImGuiCol_CheckMark]=colors[ImGuiCol_PlotLines]=accent;
    colors[ImGuiCol_SliderGrabActive]={.91f,.72f,.37f,1};
}
