#pragma once
#include "imgui.h"
#include "StationMap.h"
#include <cstdio>

inline std::string ObjectiveHint(PlaySession& play){
    const auto& actions=play.Bodies().Actions();
    const auto* motor=play.Bodies().Player();
    const auto& world=play.Bodies().Simulation();
    auto label=actions.Objective();
    if(!motor || !actions.Target() || !world.GetSettings(actions.Target()))return label;
    auto goal=world.GetPose(actions.Target()).position;
    const auto& path=play.navigation.Route();
    if(play.navigation.Enabled() && path.empty() && actions.Focus()!=actions.Target())return label+"    No route";
    const auto* waypoint=actions.Focus()==actions.Target()?nullptr:play.navigation.Waypoint();
    if(waypoint){goal.x=waypoint->x;goal.z=waypoint->z;}
    const auto p=world.GetPose(motor->Body()).position;
    const float turn=Navigation::TurnDegrees({p.x,p.z},{goal.x,goal.z},motor->Yaw());
    const float angle=std::abs(turn);
    char direction[32]{};
    if(angle<12.f || angle>=168.f)
        std::snprintf(direction,sizeof(direction),"%s",angle<12.f?"Ahead":"Behind");
    else std::snprintf(direction,sizeof(direction),"%s %.0f deg",turn>0?"Right":"Left",angle);
    char suffix[80]{};
    std::snprintf(suffix,sizeof(suffix),"    %s%s  %.1f m",waypoint?"Next  ":"",direction,
                  std::hypot(goal.x-p.x,goal.z-p.z));
    return label+suffix;
}

// Called immediately after the game image, while its item bounds are current.
inline void DrawMissionHUD(PlaySession& play,float width,float height,bool mission,const char* finishHint){
    const auto* player=play.Bodies().Player();
    const bool finished=play.Complete();
    if(play.navigation.Enabled())DrawStationMap(play,ImGui::GetItemRectMin(),width,height);
    const auto& actions=play.Bodies().Actions();
    const auto& health=play.Bodies().Health();
    if(player && (!actions.Empty() || health.Enabled()) && (!play.Paused() || finished)){
        auto* draw=ImGui::GetWindowDrawList();
        const auto corner=ImGui::GetItemRectMin();
        const float cx=corner.x+width*.5f,cy=corner.y+height*.5f;
        draw->PushClipRect(corner,ImGui::GetItemRectMax(),true);
        const auto ink=actions.Focus()?IM_COL32(105,255,194,255):IM_COL32(235,245,255,240);
        if(!actions.Empty() && !finished){
            draw->AddCircleFilled({cx,cy},4.f,IM_COL32(7,15,24,200));
            draw->AddCircleFilled({cx,cy},2.f,ink);
        }
        if(health.Enabled()){
            const float hp=float(health.Current())/float(health.Maximum());
            const float x=corner.x+18,y=corner.y+18;
            const float w=(std::min)(210.f,width*.42f);
            const auto bar=hp>.3f?IM_COL32(67,224,172,255):IM_COL32(255,97,77,255);
            draw->AddRectFilled({x-8,y-7},{x+w+8,y+ImGui::GetFontSize()+16},IM_COL32(9,20,31,230),5);
            const auto label="HP  "+std::to_string(health.Current())+" / "+std::to_string(health.Maximum());
            draw->AddText({x,y},IM_COL32_WHITE,label.c_str());
            const float top=y+ImGui::GetFontSize()+4;
            draw->AddRectFilled({x,top},{x+w,top+5},IM_COL32(60,79,90,255));
            draw->AddRectFilled({x,top},{x+w*hp,top+5},bar);
        }
        if(actions.Focus())draw->AddCircle({cx,cy},8.f,ink,24,1.5f);
        auto banner=[&](const std::string& msg,float y){
            if(msg.empty())return;
            const auto size=ImGui::CalcTextSize(msg.c_str());
            const float x=cx-size.x*.5f;
            draw->AddRectFilled({x-12,y-6},{x+size.x+12,y+size.y+6},IM_COL32(8,19,30,225),5.f);
            draw->AddText({x,y},ink,msg.c_str());
        };
        if(finished){
            char stats[128]{};
            std::snprintf(stats,sizeof(stats),"%.2f s    /    %u items    /    %u deaths",
                play.Ticks()/60.,actions.Secured(),health.Deaths());
            const float gap=ImGui::GetFontSize()+20;
            draw->AddRectFilled(corner,ImGui::GetItemRectMax(),IM_COL32(4,14,24,150));
            banner(mission?"SIGNAL RESTORED   /   EVACUATED":"RUN COMPLETE",cy-gap);
            banner(stats,cy);
            banner(finishHint,cy+gap);
        }else{
            if(actions.HasObjective())banner(ObjectiveHint(play),corner.y+height*.73f);
            banner(actions.Prompt(),cy+22);
            if(play.Ticks()<play.noticeUntil)banner(play.notice,corner.y+height*.86f);
        }
        draw->PopClipRect();
    }
}

inline void ReadMissionInput(PlaySession& play){
    const auto& io=ImGui::GetIO();
    const auto pressed=[](ImGuiKey key){return ImGui::IsKeyPressed(key,false);};
    const auto* player=play.Bodies().Player();
    auto axis=[](ImGuiKey plus,ImGuiKey minus){return float(ImGui::IsKeyDown(plus))-float(ImGui::IsKeyDown(minus));};
    play.input.forward=axis(ImGuiKey_W,ImGuiKey_S);
    play.input.side=axis(ImGuiKey_D,ImGuiKey_A);
    play.input.turn=axis(ImGuiKey_E,ImGuiKey_Q);
    if(player){
        play.input.sprint=io.KeyShift;
        play.input.interact|=pressed(ImGuiKey_F);
        play.input.jump|=pressed(ImGuiKey_Space);
        play.input.reset|=pressed(ImGuiKey_R);
        if(ImGui::IsMouseDown(ImGuiMouseButton_Right)){
            play.input.lookX+=io.MouseDelta.x*.004f;
            play.input.lookY+=io.MouseDelta.y*.004f;
        }
    }
}
