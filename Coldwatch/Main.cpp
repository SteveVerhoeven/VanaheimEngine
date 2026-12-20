#include "VanaheimPCH.h"
#include "Application.h"
#include "AssetPack.h"
#include <cstring>
#include "VanaheimEngine.h"
#include "Timer.h"
#include "Window.h"
#include "Graphics.h"
#include "imgui.h"
#include "backends/imgui_impl_win32.h"
#include "backends/imgui_impl_dx11.h"
#include "Runtime/Mission.h"
#include "Runtime/MissionHUD.h"
#include "Runtime/ProfilerUI.h"
#include <filesystem>
#include <stdexcept>

namespace {
constexpr unsigned audioFirst=17, audioLast=23;
constexpr unsigned routeFirst=24, routeLast=35;
constexpr unsigned smokeFrames=routeLast;
constexpr const char* fontPath="../VanaheimEngine/Resources/Fonts/Roboto/Roboto-Regular.ttf";

void SelectGameDirectory(){
    std::wstring path(32768,L'\0');
    const DWORD n=GetModuleFileNameW(nullptr,path.data(),static_cast<DWORD>(path.size()));
    if(!n || n>=path.size())throw std::runtime_error("Cannot locate Coldwatch.exe.");
    path.resize(n);
    std::filesystem::current_path(std::filesystem::path(path).parent_path());
    AssetPack::Mount("Coldwatch.pak");
    const auto& assets=*AssetPack::mounted;
    for(const char* item:{fontPath,"../Game/Assets/Characters/SignalKeeper.gltf",
        "../VanaheimEngine/Resources/Shaders/ToneMap.fx",
        "../VanaheimEngine/Resources/Shaders/PosCol3D_MeshTest.fx"}){
        assets.Require(item);
    }
}

class GameHost final : public Application {
    const bool smoke;
    bool platform=false,renderer=false,restart=false,profile=false,mixVisible=false;
    unsigned frame=0;
    std::string snapshot,packLabel;
    std::unique_ptr<PlaySession> play;
    void Start(){
        play.reset();
        auto* source=Locator::GetSceneManagerService()->GetActiveGameScene();
        play=PlaySession::Start(snapshot,*source->GetSceneCamera());
        if(!play->Bodies().Player() || !play->Bodies().Actions().HasObjective() ||
           !play->Keeper() || !play->navigation.Enabled())
            throw std::runtime_error("Signal 07 could not start.");
        restart=false;
    }

    // Retain the original leg for deterministic controller input. The HUD
    // and capture checks always use the live planner, including replans.
    Navigation::Path smokeLeg;
    size_t nextBend=1;
    unsigned stepsPerFrame=0;
    void RouteSmoke(){
        if(frame==routeFirst){
            Start();
            smokeLeg=play->navigation.Route();
            if(smokeLeg.size()<3 || !play->navigation.AvoidingDamage())
                throw std::runtime_error("Missing safe station detour");
            const float stride=Physics::Movement{}.speed/60.f;
            const auto travel=static_cast<unsigned>(std::ceil(Navigation::Length(smokeLeg)/stride));
            constexpr unsigned moves=routeLast-routeFirst-1;
            stepsPerFrame=(travel+static_cast<unsigned>(smokeLeg.size())+moves-1)/moves;
            if(stepsPerFrame>60)throw std::runtime_error("Unexpected station detour length");
            return;
        }
        auto& bodies=play->Bodies();
        const auto* motor=bodies.Player();
        const auto position=[&](){return bodies.Simulation().GetPose(motor->Body()).position;};
        if(frame==routeLast){
            const auto p=position();
            const auto goal=play->navigation.Destination();
            const float dx=goal.x-p.x,dz=goal.z-p.z;
            play->input={};
            play->input.lookX=std::atan2(dx,dz)-motor->Yaw();
            play->input.lookY=std::atan2(p.y+.72f-goal.y,std::hypot(dx,dz))-motor->Pitch();
            play->input.interact=true;
            play->Advance(1.f/60.f);
            if(bodies.Actions().Secured()!=1 || play->navigation.Destination().x<=0)
                throw std::runtime_error("West pickup did not reroute to the east fuse");
            return;
        }
        for(unsigned tick=0;tick<stepsPerFrame && nextBend<smokeLeg.size();){
            const auto p=position();
            const float dx=smokeLeg[nextBend].x-p.x,dz=smokeLeg[nextBend].z-p.z;
            const float remaining=std::hypot(dx,dz);
            if(remaining<.012f){++nextBend;continue;}
            const float c=std::cos(motor->Yaw()),s=std::sin(motor->Yaw());
            const float divisor=(std::max)(remaining,Physics::Movement{}.speed/60.f);
            play->input={};
            play->input.side=(dx*c-dz*s)/divisor;
            play->input.forward=(dx*s+dz*c)/divisor;
            play->Advance(1.f/60.f);
            ++tick;
        }
    }
    void CaptureRoute(Graphics* gfx){
        const auto& nav=play->navigation;
        const auto& path=nav.Route();
        const auto& hp=play->Bodies().Health();
        if(!nav.showMap || !nav.AvoidingDamage() || path.size()<2 || hp.Current()!=hp.Maximum() ||
           nav.Target()!=play->Bodies().Actions().Target())
            throw std::runtime_error("Station guidance lost or player damaged");
        for(size_t i=1;i<path.size();++i)
            if(!nav.SafeSurface().Clear(path[i-1],path[i]))
                throw std::runtime_error("Unsafe live route segment");
        const auto name="smoke-v094-route-"+std::to_string(frame)+".bmp";
        if(FAILED(gfx->CaptureSmokeFrame(name.c_str())))throw std::runtime_error("Route capture failed");
        std::ofstream trace("smoke-route.txt",frame==routeFirst?std::ios::trunc:std::ios::app);
        if(frame==routeFirst)trace<<"frame,tick,x,z,metres,points,target,secured,health\n";
        trace<<frame<<','<<play->Ticks()<<','<<path.front().x<<','<<path.front().z<<','
             <<Navigation::Length(path)<<','<<path.size()<<','<<nav.Target()<<','
             <<play->Bodies().Actions().Secured()<<','<<hp.Current()<<std::endl;
        if(!trace)throw std::runtime_error("Route trace write failed");
    }

    // Exercise the same session and replay path as the player in a short WARP run.
    void SmokeUpdate(){
        if(frame>=routeFirst && frame<=routeLast){RouteSmoke();return;}
        // Render one identical simulation tick through both shadow paths.
        if(frame==11 || frame==12){
            play->World().UseReferenceShadows(frame==11);
            if(frame==12)return;
        }
        if(frame==8)restart=true;
        if(restart){
            Start();
            if(play->Ticks()!=0 || play->Paused())throw std::runtime_error("Replay failed");
            return;
        }
        if(frame==6)play->Pause(true);
        if(frame==7)play->Pause(false);
        const auto before=play->Ticks();
        const bool turn=frame>=audioFirst && frame<=audioLast;
        play->input.forward=turn?0.f:1.f;
        if(turn && frame>audioFirst)play->input.lookX=3.14159265f/(audioLast-audioFirst);
        play->Advance(1.f/60.f);
        if(play->Ticks()!=before+(frame==6?0u:1u))throw std::runtime_error("Runtime tick failed");
    }

    void StereoPanel(){
        const auto& audio=play->audio;
        const auto* view=ImGui::GetMainViewport();
        const float font=ImGui::GetFontSize();
        ImGui::SetNextWindowViewport(view->ID);
        ImGui::SetNextWindowPos({view->Pos.x+12,view->Pos.y+font*4.5f},ImGuiCond_Always);
        ImGui::SetNextWindowSize({20.f*font,11.f*font});
        constexpr auto flags=ImGuiWindowFlags_NoDecoration|ImGuiWindowFlags_NoInputs|
            ImGuiWindowFlags_NoDocking|ImGuiWindowFlags_NoSavedSettings|ImGuiWindowFlags_NoFocusOnAppearing;
        const bool shown=ImGui::Begin("##StereoMix",nullptr,flags);
        if(shown){
            ImGui::TextColored({.43f,.94f,.84f,1.f},"SPATIAL AUDIO    /    F7");
            ImGui::TextDisabled("%s   /   Linear gain",audio.Available()?"XAudio2":"Offline");
            ImGui::Separator();
            const auto row=[&](const char* name,SpatialAudio::Stereo gain){
                ImGui::Text("%-7s   L %.3f    R %.3f",name,gain.left,gain.right);
                const auto p=ImGui::GetCursorScreenPos();
                auto* draw=ImGui::GetWindowDrawList();
                const float w=ImGui::GetContentRegionAvail().x, mid=p.x+w*.5f;
                const float h=font*.38f;
                draw->AddRectFilled(p,{p.x+w,p.y+h},IM_COL32(44,68,81,255),2);
                // Square-root scale keeps quiet emitters legible. Values above are linear.
                const float half=w*.5f-1.f;
                draw->AddRectFilled({mid-1-half*std::sqrt(gain.left),p.y},{mid-1,p.y+h},IM_COL32(92,232,204,255));
                draw->AddRectFilled({mid+1,p.y},{mid+1+half*std::sqrt(gain.right),p.y+h},IM_COL32(255,191,100,255));
                ImGui::Dummy({w,h+3});
            };
            row("Cable",audio.Gains(StationSounds::Cable));
            row("Heater",audio.Gains(StationSounds::Heater));
            if(audio.muted)ImGui::TextDisabled("Muted");
        }
        ImGui::End();
        if(smoke && !shown)throw std::runtime_error("Stereo gain display hidden");
    }
    void CaptureStereo(Graphics* gfx){
        const auto& audio=play->audio;
        const auto cable=audio.Gains(StationSounds::Cable);
        const auto heater=audio.Gains(StationSounds::Heater);
        if(!audio.Enabled() || audio.Available() || audio.Suspended() ||
           !(cable.left>0 && cable.right>0 && heater.left>0 && heater.right>0) ||
           (frame==audioFirst && !(cable.left>cable.right && heater.right>heater.left)) ||
           (frame==audioLast && !(cable.right>cable.left && heater.left>heater.right)))
            throw std::runtime_error("Offline station stereo turn failed");
        const auto path="smoke-v093-stereo-"+std::to_string(frame)+".bmp";
        if(FAILED(gfx->CaptureSmokeFrame(path.c_str())))throw std::runtime_error("Stereo capture failed");
        std::ofstream trace("smoke-stereo.txt",frame==audioFirst?std::ios::trunc:std::ios::app);
        if(frame==audioFirst)trace<<"frame,yaw,cableL,cableR,heaterL,heaterR\n";
        trace<<frame<<','<<play->Bodies().Player()->Yaw()<<','<<cable.left<<','<<cable.right
             <<','<<heater.left<<','<<heater.right<<std::endl;
        if(!trace)throw std::runtime_error("Stereo trace write failed");
    }

    void PauseMenu(){
        auto& sound=play->audio;
        ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(),ImGuiCond_Always,{.5f,.5f});
        ImGui::SetNextWindowSize({ImGui::GetFontSize()*23.f,ImGui::GetFontSize()*22.f});
        ImGui::Begin("##pause",nullptr,ImGuiWindowFlags_NoDecoration|ImGuiWindowFlags_NoSavedSettings|
            ImGuiWindowFlags_NoMove);
        ImGui::TextColored({.43f,.94f,.84f,1.f},"COLDWATCH    /    SIGNAL 07");
        ImGui::TextUnformatted("Mission paused");
        ImGui::Separator();
        ImGui::TextWrapped("Recover both fuses and restore the rail signal. Follow the route to the exit.");
        ImGui::TextDisabled("WASD move    Shift sprint    Space jump");
        ImGui::TextDisabled("RMB look    Q / E turn    F use    R reset");
        ImGui::TextDisabled("N map    F7 stereo    F8 profiler");
        if(sound.Available()){
            ImGui::Checkbox("Mute",&sound.muted);
            ImGui::SliderFloat("Effects",&sound.effects,0.f,1.f,"%.2f",ImGuiSliderFlags_AlwaysClamp);
            ImGui::SliderFloat("Ambience",&sound.ambience,0.f,1.f,"%.2f",ImGuiSliderFlags_AlwaysClamp);
            ImGui::SliderFloat("Music",&sound.music,0.f,1.f,"%.2f",ImGuiSliderFlags_AlwaysClamp);
        }else ImGui::TextDisabled("Audio offline");
        if(ImGui::Button("Resume    Esc",{-1,0}))play->Pause(false);
        if(ImGui::Button("Restart mission",{-1,0}))restart=true;
        if(ImGui::Button("Quit to desktop",{-1,0}))Locator::GetInputManagerService()->QuitGame();
        ImGui::End();
    }
public:
    explicit GameHost(bool testing):Application("Coldwatch"),smoke(testing){}
    ~GameHost() override{
        play.reset();
        if(renderer)ImGui_ImplDX11_Shutdown();
        if(platform)ImGui_ImplWin32_Shutdown();
        if(ImGui::GetCurrentContext())ImGui::DestroyContext();
    }
    void Initialize() override{
        const auto window=Locator::GetWindowService()->GetWindowHandle();
        SetWindowTextW(window,L"Coldwatch - Signal 07");
        IMGUI_CHECKVERSION();
        ImGui::CreateContext();
        auto& io=ImGui::GetIO();
        io.IniFilename=nullptr;
        io.LogFilename=nullptr;
        auto* gfx=Locator::GetGraphicsService();
        platform=ImGui_ImplWin32_Init(window);
        renderer=platform && ImGui_ImplDX11_Init(gfx->GetDevice(),gfx->GetDeviceContext());
        if(!renderer)throw std::runtime_error("Cannot initialize the game display.");
        const float scale=std::clamp(static_cast<float>(Locator::GetWindowService()->GetWindowHeight())/720.f,1.f,2.f);
        const auto& assets=*AssetPack::mounted;
        packLabel="Coldwatch.pak    /    "+std::to_string(assets.Count())+" assets    /    "+
            std::to_string(assets.Bytes()/1024)+" KiB";
        const auto& font=assets.Require(fontPath);
        void* copy=ImGui::MemAlloc(font.size());
        if(!copy)throw std::bad_alloc();
        std::memcpy(copy,font.data(),font.size());
        // The font atlas takes ownership of this copy.
        io.FontDefault=io.Fonts->AddFontFromMemoryTTF(copy,static_cast<int>(font.size()),16.f*scale);
        if(!io.FontDefault)throw std::runtime_error("Cannot load the game font.");
        auto& style=ImGui::GetStyle();
        style.WindowPadding={18,16};
        style.FramePadding={9,5};
        style.WindowRounding=6;
        style.FrameRounding=4;
        style.Colors[ImGuiCol_WindowBg]={.025f,.066f,.10f,.98f};
        style.Colors[ImGuiCol_Button]={.08f,.24f,.28f,1};
        style.Colors[ImGuiCol_ButtonHovered]={.12f,.44f,.45f,1};
        style.ScaleAllSizes(scale);
    }
    void PostInitialize() override{
        auto& source=CreateSignalStation();
        snapshot=SceneSerializer{}.Snapshot(source);
        Start();
    }
    void Update() override{
        ++frame;
        if(smoke){SmokeUpdate();return;}
        if(restart){Start();return;}
        if(GetForegroundWindow()!=Locator::GetWindowService()->GetWindowHandle() && !play->Paused())
            play->Pause(true);
        play->Advance(Locator::GetTimerService()->GetElapsedTime());
    }
    void FixedUpdate() override{}
    bool PreSideCamRender() override{return false;}
    void Prerender() override{
        ImGui_ImplDX11_NewFrame();
        ImGui_ImplWin32_NewFrame();
        ImGui::NewFrame();
    }
    void Render() override{
        if(!smoke && !ImGui::GetIO().WantTextInput){
            auto pressed=[](ImGuiKey key){return ImGui::IsKeyPressed(key,false);};
            if(pressed(ImGuiKey_F7))mixVisible=!mixVisible;
            if(pressed(ImGuiKey_F8))profile=!profile;
            if(play->Complete()){
                if(pressed(ImGuiKey_Enter))restart=true;
                if(pressed(ImGuiKey_Escape))Locator::GetInputManagerService()->QuitGame();
            }else if(pressed(ImGuiKey_Escape) || pressed(ImGuiKey_P))play->Pause(!play->Paused());
            if(pressed(ImGuiKey_N))play->navigation.showMap=!play->navigation.showMap;
            if(!play->Paused() && !play->Complete() && !ImGui::GetIO().KeyAlt)ReadMissionInput(*play);
            else play->input={};
        }
        const auto* view=ImGui::GetMainViewport();
        ImGui::SetNextWindowPos(view->Pos);
        ImGui::SetNextWindowSize(view->Size);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,{0,0});
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize,0.f);
        ImGui::Begin("##mission",nullptr,ImGuiWindowFlags_NoDecoration|ImGuiWindowFlags_NoInputs|
            ImGuiWindowFlags_NoMove|ImGuiWindowFlags_NoSavedSettings|ImGuiWindowFlags_NoBringToFrontOnFocus);
        ImGui::PopStyleVar(2);
        const float width=(std::min)(view->Size.x,view->Size.y*16.f/9.f);
        const float height=width*9.f/16.f;
        ImGui::SetCursorPos({(view->Size.x-width)*.5f,(view->Size.y-height)*.5f});
        ImGui::Image(Locator::GetGraphicsService()->GetShaderResourceView_Game(),{width,height});
        DrawMissionHUD(*play,width,height,true,"Enter to replay    /    Esc to quit");
        if(!play->Complete() && !play->Paused()){
            const auto corner=ImGui::GetItemRectMin();
            auto* draw=ImGui::GetWindowDrawList();
            const float bottom=corner.y+height;
            const float top=bottom-ImGui::GetFontSize()-14;
            draw->AddRectFilled({corner.x,top},{corner.x+width,bottom},IM_COL32(6,16,24,226));
            draw->AddText({corner.x+16,top+7},IM_COL32(115,240,214,255),"COLDWATCH    /    SIGNAL 07");
            const char* hint="WASD move    RMB look    F use    N map    Esc pause";
            draw->AddText({corner.x+width-ImGui::CalcTextSize(hint).x-16,top+7},IM_COL32_WHITE,hint);
        }
        ImGui::End();
        if(play->Paused())PauseMenu();
        if(!play->Paused() && !play->Complete() && (mixVisible || (smoke && frame>=audioFirst && frame<=audioLast)))
            StereoPanel();
        if(profile || (smoke && frame>=8 && frame<=16)){
            const bool visible=ProfilerUI::Overlay(Locator::GetGraphicsService()->profiler.history,smoke,packLabel.c_str());
            if(smoke && !visible)throw std::runtime_error("Game data overlay missing");
        }
    }
    void Postrender() override{
        ImGui::Render();
        ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
        if(!smoke)return;
        auto* gfx=Locator::GetGraphicsService();
        if(frame>=2 && frame<=7){
            const auto path="smoke-v097-runtime-0"+std::to_string(frame)+".bmp";
            if(FAILED(gfx->CaptureSmokeFrame(path.c_str())))throw std::runtime_error("Runtime capture failed");
        }
        if(frame>=8 && frame<=10){
            const auto path=std::string("smoke-v098-pack-")+(frame<10?"0":"")+std::to_string(frame)+".bmp";
            if(FAILED(gfx->CaptureSmokeFrame(path.c_str())))throw std::runtime_error("Pack capture failed");
        }
        if(frame==11 || frame==12){
            const char* scene=frame==11?"smoke-v099-reference.bmp":"smoke-v099-optimized.bmp";
            if(FAILED(gfx->CapturePlay()) || !MoveFileExA("smoke-play.bmp",scene,MOVEFILE_REPLACE_EXISTING))
                throw std::runtime_error("Shadow comparison capture failed");
        }
        // The profiler displays the last completed frame. Frame 12 shows
        // the reference sample, 13 shows the optimized sample at the same tick.
        if(frame>=12 && frame<=16){
            const auto path="smoke-v099-shadows-"+std::to_string(frame)+".bmp";
            if(FAILED(gfx->CaptureSmokeFrame(path.c_str())))throw std::runtime_error("Shadow overlay capture failed");
        }
        if(frame>=audioFirst && frame<=audioLast)CaptureStereo(gfx);
        if(frame>=routeFirst && frame<=routeLast)CaptureRoute(gfx);
        if(frame==smokeFrames){
            if(Locator::GetEditorService() || !play->World().GetShadowDraws() || !play->Ticks())
                throw std::runtime_error("Standalone scene failed");
            std::ofstream pack("smoke-pack.txt");
            pack<<packLabel<<std::endl;
            if(!pack)throw std::runtime_error("Pack result write failed");
            std::ofstream out("smoke-standalone.txt");
            out<<"Coldwatch.exe x64 | DX11 WARP | player, Keeper, route, pause, resume, replay, shadows passed"<<std::endl;
            if(!out)throw std::runtime_error("Runtime result write failed");
        }
    }
};
}

int WINAPI WinMain(HINSTANCE instance,HINSTANCE,LPSTR,int){
    static_assert(sizeof(void*)==8,"Coldwatch requires x64");
    const bool smoke=GetEnvironmentVariableA("VANAHEIM_SMOKE",nullptr,0)!=0;
    try{
        SelectGameDirectory();
        if(FAILED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED)))throw std::runtime_error("COM startup failed.");
        struct ComScope { ~ComScope(){CoUninitialize();} } com;
        VanaheimEngine engine;
        if(!engine.Initialize(instance))throw std::runtime_error("DX11 startup failed.");
        GameHost game(smoke);
        game.Initialize();
        game.PostInitialize();
        const int result=engine.EngineLoop(game,smokeFrames);
        return !smoke && result==69?0:result;
    }catch(const std::exception& ex){
        if(smoke)std::ofstream("smoke-errors.txt",std::ios::app)<<ex.what()<<std::endl;
        else MessageBoxA(nullptr,ex.what(),"Coldwatch startup or runtime error",MB_ICONERROR|MB_OK);
        return 5;
    }
}
