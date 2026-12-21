#pragma once
#include "FrameProfiler.h"
#include "imgui.h"
#include <Windows.h>
#include <Psapi.h>
#pragma comment(lib,"psapi.lib")

namespace ProfilerUI {
struct MemorySample {
    std::uint64_t resident=0,privateCommit=0;
    bool available=false;
};
// Process-level counters only; no claimed GPU/VRAM usage. Sample once per
// second so a continuously visible panel does not add a per-frame syscall.
inline const MemorySample& Memory(){
    static MemorySample sample;
    static auto next=(Profiling::Clock::time_point::min)();
    const auto now=Profiling::Clock::now();
    if(now>=next){
        next=now+std::chrono::seconds(1);
        PROCESS_MEMORY_COUNTERS_EX info{};
        info.cb=sizeof(info);
        sample={};
        if(GetProcessMemoryInfo(GetCurrentProcess(),reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&info),sizeof(info))){
            sample={static_cast<std::uint64_t>(info.WorkingSetSize),static_cast<std::uint64_t>(info.PrivateUsage),true};
        }
    }
    return sample;
}
inline void ResourceMetrics(const Profiling::Sample& last){
    const auto& memory=Memory();
    ImGui::Text("Draws %u  /  indices %llu",last.draws,static_cast<unsigned long long>(last.indices));
    if(memory.available){
        constexpr double mib=1024.*1024.;
        ImGui::Text("Working set %.1f MiB",memory.resident/mib);
        ImGui::Text("Private commit %.1f MiB",memory.privateCommit/mib);
    }else{
        ImGui::TextDisabled("Process memory unavailable");
    }
    ImGui::TextDisabled("GPU memory: not instrumented");
}

inline void Metrics(const Profiling::History& frames){
    if(!frames.Count()){
        ImGui::TextDisabled("Waiting for a complete frame");
        return;
    }
    const auto& last=frames.Latest();
    const auto stats=frames.Stats();
    ImGui::TextColored({.36f,.88f,.76f,1.f},"CPU   %.2f ms    /    %u frames",last.Total(),frames.Count());
    ImGui::Text("Mean %.2f    P95 %.2f    Peak %.2f",stats.mean,stats.p95,stats.peak);
    if(frames.Count()>1){
        std::array<float,Profiling::History::Capacity> times;
        for(unsigned i=0;i<frames.Count();++i)times[i]=static_cast<float>(frames.At(i).Total());
        ImGui::PlotLines("##CPU",times.data(),static_cast<int>(frames.Count()),0,nullptr,
                         0.f,static_cast<float>((std::max)(stats.peak,33.34)),{(std::max)(16.f,ImGui::GetContentRegionAvail().x),38.f});
    }
    ImGui::Text("%u over 16.67 ms    /    %u fixed steps",stats.slow,last.fixedSteps);
    ImGui::Text("Update %6.2f    Render  %6.2f",last.update,last.render);
    ImGui::Text("UI         %6.2f    Present %6.2f",last.ui,last.present);
    ResourceMetrics(last);
    for(unsigned i=frames.Count();i>0;--i){
        const auto& s=frames.At(i-1);
        if(s.gpu<0)continue;
        ImGui::Text("GPU %.2f ms    /    %u frames ago",s.gpu,frames.Count()-i);
        return;
    }
    ImGui::TextDisabled("GPU timing pending or unavailable");
}

inline bool Overlay(const Profiling::History& frames,bool smoke,const char* assets=nullptr){
    const auto* view=ImGui::GetMainViewport();
    const float font=ImGui::GetFontSize();
    ImGui::SetNextWindowViewport(view->ID);
    ImGui::SetNextWindowPos({view->Pos.x+view->Size.x-12,view->Pos.y+48},ImGuiCond_Always,{1,0});
    ImGui::SetNextWindowSize({(std::min)(view->Size.x-24,24.f*font),
        (assets?15.f:14.f)*ImGui::GetTextLineHeightWithSpacing()+48.f+ImGui::GetStyle().WindowPadding.y});
    ImGui::SetNextWindowBgAlpha(.97f);
    constexpr auto flags=ImGuiWindowFlags_NoDecoration|ImGuiWindowFlags_NoInputs|
        ImGuiWindowFlags_NoDocking|ImGuiWindowFlags_NoSavedSettings|ImGuiWindowFlags_NoFocusOnAppearing;
    const bool shown=ImGui::Begin("##FrameProfiler",nullptr,flags);
    if(shown){
        ImGui::TextUnformatted(smoke?"FRAME PROFILER    /    DX11 WARP":"FRAME PROFILER    /    F8 to hide");
        if(assets)ImGui::TextColored({.98f,.76f,.38f,1}, "%s",assets);
        ImGui::Separator();
        Metrics(frames);
        if(frames.Count()){
            const auto& s=frames.Latest();
            ImGui::TextDisabled("%s  #%llu    %u total draws",
                s.playing?"Play":"Editor",static_cast<unsigned long long>(s.id),s.draws);
            ImGui::TextColored({.36f,.88f,.76f,1.f},"Shadow draws    %u sent    /    %u skipped",
                s.shadows,s.shadowCulled);
            if(smoke && !GetEnvironmentVariableA("VANAHEIM_SMOKE_PLAY",nullptr,0)){
                const auto& memory=Memory();
                const bool newFile=!std::ifstream("smoke-s14-performance.txt").good();
                std::ofstream out("smoke-s14-performance.txt",std::ios::app);
                if(newFile)out<<"frame,cpu_ms,draws,indices,resident_bytes,private_bytes,available\n";
                out.imbue(std::locale::classic());
                out<<s.id<<','<<std::fixed<<std::setprecision(6)<<s.Total()<<','<<s.draws<<','<<s.indices<<','
                    <<memory.resident<<','<<memory.privateCommit<<','<<memory.available<<'\n';
            }
        }
    }
    ImGui::End();
    return shown && frames.Count()>0;
}
}
