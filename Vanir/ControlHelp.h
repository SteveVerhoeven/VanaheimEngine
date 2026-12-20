#pragma once
#include "imgui.h"
#include "imgui_internal.h"
#include <algorithm>
#include <fstream>

namespace ControlHelp {
inline bool Smoke(){
    static const bool enabled=GetEnvironmentVariableA("VANAHEIM_SMOKE",nullptr,0)!=0 &&
        !GetEnvironmentVariableA("VANAHEIM_SMOKE_PLAY",nullptr,0);
    return enabled;
}

// Feed the regular ImGui input queue, including the actual popup hit test.
inline void SmokeInput(){
    if(!Smoke())return;
    const int n=ImGui::GetFrameCount()+1;
    auto& io=ImGui::GetIO();
    io.ConfigInputTrickleEventQueue=false;
    if(n==20 || n==21)io.AddKeyEvent(ImGuiKey_Enter,n==20);
    if(n==2)io.AddMousePosEvent(307,65);
    else if(n==3)io.AddMousePosEvent(178,65);
    else if(n==10 || n==11)io.AddMousePosEvent(861,26);
    else if(n==12)io.AddMousePosEvent(414,66);
    else if(n==14 || n==15)io.AddMousePosEvent(275,109);
    else io.AddMousePosEvent(465,47);
}

inline void Describe(const char* description,const char* key=nullptr,const char* reason=nullptr){
    if(!ImGui::IsItemVisible())return;
    const bool disabled=(GImGui->LastItemData.InFlags & ImGuiItemFlags_Disabled)!=0;
    const bool hover=ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled);
    const bool held=!disabled && ImGui::IsItemActive() && ImGui::IsMouseDown(0);
    const auto id=ImGui::GetItemID();
    // Only the current and most recently departed items can be animated.
    // Avoid retaining state for every object ever visited in the hierarchy.
    struct Motion { ImGuiID id=0; int frame=0; double start=0; float level=0; };
    static Motion hot,leaving;
    const int frame=ImGui::GetFrameCount();
    const double now=ImGui::GetTime();
    if(hot.id && (frame>hot.frame+1 || (hot.id==id && !hover) || (hover && hot.id!=id))){
        leaving=hot;
        leaving.start=now-ImGui::GetIO().DeltaTime;
        hot={};
    }
    const auto a=ImGui::GetItemRectMin(), b=ImGui::GetItemRectMax();
    float level=0;
    if(hover){
        if(!hot.id)hot={id,frame,now,0};
        hot.frame=frame;
        hot.level=(std::min)(1.f,.14f+static_cast<float>(now-hot.start)*7.f);
        level=hot.level;
    }else if(leaving.id==id && frame<=leaving.frame+2){
        level=leaving.level*(std::max)(0.f,1.f-static_cast<float>(now-leaving.start)*10.f);
        leaving.frame=frame;
    }
    if(level<=0 && !held)return;
    auto* draw=ImGui::GetWindowDrawList();
    const ImVec4 accent=disabled?ImVec4(.99f,.71f,.32f,1):ImVec4(.25f,.82f,.92f,1);
    auto color=[&](float alpha){return ImGui::ColorConvertFloat4ToU32({accent.x,accent.y,accent.z,alpha});};
    draw->AddRectFilled(a,b,color(held?.36f:level*(disabled?.05f:.17f)),3.f);
    draw->AddRect(a,b,color(held?1.f:level*.86f),3.f,0,held?2.f:1.f);
    if(!hover || held || (!Smoke() && now-hot.start<.32))return;
    if(Smoke()){
        std::ofstream("smoke-ui01.txt",std::ios::app)<<frame<<" "<<description<<" disabled="<<disabled<<std::endl;
    }
    // Render last, outside the panel clip, without taking focus or changing
    // LastItemData. This also keeps disabled items and menu rows inspectable.
    const auto* v=ImGui::GetWindowViewport();
    const float pad=9.f, line=ImGui::GetTextLineHeightWithSpacing();
    const char* why=disabled?reason:nullptr;
    const float width=(std::max)(ImGui::CalcTextSize(description).x,why?ImGui::CalcTextSize(why).x:0.f)
        +2*pad+(key?ImGui::CalcTextSize(key).x+20.f:0.f);
    const float height=2*pad+line*(why?2.f:1.f);
    float x=(std::max)(v->Pos.x+4,(std::min)(a.x,v->Pos.x+v->Size.x-width-4));
    float y=b.y+height+9<v->Pos.y+v->Size.y?b.y+6:a.y-height-6;
    if(ImGui::GetCurrentWindow()->Flags & ImGuiWindowFlags_Popup){
        const auto origin=ImGui::GetWindowPos();
        const float right=origin.x+ImGui::GetWindowWidth()+6;
        if(right+width<v->Pos.x+v->Size.x || origin.x-width-6>v->Pos.x){
            x=right+width<v->Pos.x+v->Size.x?right:origin.x-width-6;
            y=(std::min)(a.y,v->Pos.y+v->Size.y-height-4);
        }
    }
    auto* front=ImGui::GetForegroundDrawList();
    front->AddRectFilled({x,y},{x+width,y+height},IM_COL32(13,22,32,252),5);
    front->AddRect({x,y},{x+width,y+height},color(.8f),5);
    front->AddText({x+pad,y+pad},IM_COL32_WHITE,description);
    if(key)front->AddText({x+width-pad-ImGui::CalcTextSize(key).x,y+pad},color(1),key);
    if(why)front->AddText({x+pad,y+pad+line},color(1),why);
}

inline bool Small(const char* label,const char* help,const char* key=nullptr,const char* reason=nullptr){
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered,ImGui::GetStyleColorVec4(ImGuiCol_Button));
    const bool clicked=ImGui::SmallButton(label);
    ImGui::PopStyleColor();
    Describe(help,key,reason);
    return clicked;
}
inline bool Menu(const char* label,const char* help,const char* key=nullptr,bool enabled=true,const char* reason=nullptr){
    const bool clicked=ImGui::MenuItem(label,key,false,enabled);
    Describe(help,key,reason);
    return clicked;
}
}
