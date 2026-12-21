#pragma once
#include "PlaySession.h"
#include "ControlHelp.h"
#include <cmath>
#include <fstream>

namespace AudioPreview {
using Cue=StationSounds::Cue;
inline constexpr Cue cues[]={StationSounds::Cable,StationSounds::Heater,StationSounds::Gate,
                             StationSounds::WestFuse,StationSounds::EastFuse};

// Use the engine panner for the curve. Stereo magnitude removes equal-power
// panning, leaving only the distance factor relative to the source level.
inline float Attenuation(const SpatialAudio::Source& source,float distance){
    auto probe=source;
    probe.position={0,0,distance};
    probe.level=1.f;
    const auto stereo=SpatialAudio::Pan({},probe);
    return std::hypot(stereo.left,stereo.right);
}
inline float Distance(SpatialAudio::Point a,SpatialAudio::Point b){
    return std::hypot(a.x-b.x,a.y-b.y,a.z-b.z);
}
inline void Draw(const StationAudio& audio){
    if(!audio.Enabled())return;
    const int frame=ImGui::GetFrameCount();
    const bool test=ControlHelp::Smoke() && frame>=177 && frame<=181;
    if(test)ImGui::SetNextItemOpen(true);
    if(!ImGui::CollapsingHeader("Spatial audio"))return;
    static int index=0;
    if(test)index=frame-177;
    ImGui::SetNextItemWidth(-1);
    ImGui::Combo("##sound-source",&index,"Faulted cable\0Heater\0Track gate\0West fuse\0East fuse\0");
    if(!audio.HasListener()){
        ImGui::TextDisabled("Waiting for the first audio update");
        return;
    }
    const auto cue=cues[index];
    const auto& src=audio.SourceFor(cue);
    const auto ear=audio.LastListener();
    const float d=Distance(ear.position,src.position);
    const float gain=Attenuation(src,d);
    const auto mixed=audio.Gains(cue);
    ImGui::Text("Distance %.1f m   Range %.1f m",d,src.radius);
    ImGui::TextDisabled("Distance gain  %.1f%%",100.f*gain);
    const auto start=ImGui::GetCursorScreenPos();
    const float w=(std::max)(16.f,ImGui::GetContentRegionAvail().x),h=ImGui::GetFontSize()*5;
    ImGui::Dummy({w,h});
    auto* pen=ImGui::GetWindowDrawList();
    pen->AddRectFilled(start,{start.x+w,start.y+h},IM_COL32(19,26,34,255),4.f);
    auto point=[&](float u,float v){return ImVec2{start.x+6+(w-12)*u,start.y+h-6-(h-12)*v};};
    for(int i=1;i<4;i++){
        pen->AddLine(point(0,i*.25f),point(1,i*.25f),IM_COL32(64,78,90,160));
        pen->AddLine(point(i*.25f,0),point(i*.25f,1),IM_COL32(64,78,90,160));
    }
    auto prev=point(0,1);
    for(int i=1;i<=48;i++){
        const float u=float(i)/48;
        auto next=point(u,Attenuation(src,src.radius*u));
        pen->AddLine(prev,next,IM_COL32(86,206,191,255),2.f);
        prev=next;
    }
    const float u=std::clamp(d/src.radius,0.f,1.f);
    const auto amber=IM_COL32(255,195,77,255);
    pen->AddLine(point(u,0),point(u,1),amber);
    pen->AddCircleFilled(point(u,gain),4,amber);
    ImGui::TextDisabled("0 m     Listener %s",d>=src.radius?"out of range":"in range");
    ImGui::TextDisabled("Channel gains after mixer");
    auto meter=[&](const char* side,float value){
        ImGui::TextUnformatted(side);ImGui::SameLine();
        char label[32];std::snprintf(label,sizeof(label),"%.3f",value);
        ImGui::ProgressBar(value,{-1,ImGui::GetFontSize()},label);
    };
    meter("L",mixed.left);meter("R",mixed.right);
    ImGui::TextDisabled("%s%s",StationSounds::Loops(cue)?"Loop":"Triggered cue",
        audio.muted?" / muted":audio.Suspended()?" / paused":"");
    if(test){
        const auto expected=SpatialAudio::Mix(SpatialAudio::Pan(ear,src),audio.effects,audio.muted);
        const auto gainsMatch=[](float a,float b){return std::abs(a-b)<.00001f;};
        const bool ok=src.radius>0 && gainsMatch(Attenuation(src,0),1) &&
            gainsMatch(Attenuation(src,src.radius*.5f),.25f) && gainsMatch(Attenuation(src,src.radius),0) &&
            gainsMatch(Attenuation(src,src.radius+1),0) && gainsMatch(expected.left,mixed.left) &&
            gainsMatch(expected.right,mixed.right) && gainsMatch(gain*src.level*audio.effects,std::hypot(mixed.left,mixed.right));
        std::ofstream(ok?"smoke-qol23.txt":"smoke-errors.txt",std::ios::app)
            <<"VE-QOL-23 source="<<index<<" radius="<<src.radius<<" distance="<<d
            <<" factor="<<gain<<" L="<<mixed.left<<" R="<<mixed.right<<" ok="<<ok<<std::endl;
    }
}
}
