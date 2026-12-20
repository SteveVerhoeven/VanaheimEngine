#pragma once
#include "PlaySession.h"

// North is world +Z. This is a read-only overlay over the game image, so
// opening the map never steals mouse look or editor picking.
inline void DrawStationMap(PlaySession& play,ImVec2 origin,float width,float height){
    const auto& nav=play.navigation;
    const auto& mesh=nav.Surface();
    const auto* motor=play.Bodies().Player();
    if(!motor || !nav.showMap || play.Complete() || !mesh.Count() || height<200)return;
    const auto& deck=nav.Deck();
    const float h=(std::min)(height*.48f,ImGui::GetFontSize()*15.f);
    const float scale=(std::min)(h/(deck.z1-deck.z0),width*.23f/(deck.x1-deck.x0));
    const float right=origin.x+width-18.f,top=origin.y+18.f;
    auto map=[&](float x,float z){
        return ImVec2{right-(deck.x1-x)*scale,top+(deck.z1-z)*scale};
    };
    auto* draw=ImGui::GetWindowDrawList();
    const auto lo=map(deck.x0,deck.z1),hi=map(deck.x1,deck.z0);
    draw->PushClipRect(origin,{origin.x+width,origin.y+height},true);
    draw->AddRectFilled({lo.x-7,lo.y-7},{hi.x+7,hi.y+ImGui::GetFontSize()+10},
                        IM_COL32(6,16,24,235),6);
    draw->PushClipRect(lo,hi,true);
    for(size_t i=0;i<mesh.Count();++i){
        const auto& cell=mesh.Area(i);
        const auto a=map(cell.x0,cell.z1),b=map(cell.x1,cell.z0);
        draw->AddRectFilled(a,b,IM_COL32(49,72,86,255));
        if(nav.showCells)draw->AddRect(a,b,IM_COL32(112,149,164,205));
    }
    for(const auto& hazard:nav.Hazards()){
        const auto a=map(hazard.x0,hazard.z1),b=map(hazard.x1,hazard.z0);
        draw->AddRectFilled(a,b,IM_COL32(234,84,59,240));
    }
    const auto& path=nav.Route();
    const auto ink=nav.AvoidingDamage()?IM_COL32(81,239,209,255):IM_COL32(255,154,84,255);
    for(size_t i=1;i<path.size();++i)
        draw->AddLine(map(path[i-1].x,path[i-1].z),map(path[i].x,path[i].z),ink,2.4f);
    if(const auto* bend=nav.Waypoint();bend && play.Bodies().Actions().Focus()!=nav.Target()){
        const auto dot=map(bend->x,bend->z);
        draw->AddCircleFilled(dot,4.5f,IM_COL32(6,16,24,255));
        draw->AddCircle(dot,4.f,ink,16,2.f);
    }
    if(nav.Target()){
        const auto goal=nav.Destination();
        const auto marker=map(goal.x,goal.z);
        draw->AddCircleFilled(marker,4.f,IM_COL32(255,191,79,255));
        draw->AddCircle(marker,6.f,IM_COL32(255,191,79,180));
    }
    if(const auto* agent=play.Keeper()){
        const auto point=agent->Position();
        const auto dot=map(point.x,point.z);
        draw->AddCircleFilled(dot,4.5f,IM_COL32(6,16,24,255));
        draw->AddCircleFilled(dot,3.f,IM_COL32(147,171,255,255));
    }
    const auto p=play.Bodies().Simulation().GetPose(motor->Body()).position;
    const auto center=map(p.x,p.z);
    const float c=std::cos(motor->Yaw()),s=std::sin(motor->Yaw());
    draw->AddCircleFilled(center,7.f,IM_COL32(4,17,28,220));
    draw->AddTriangleFilled({center.x+8*s,center.y-8*c},
        {center.x-4*s+4*c,center.y+4*c+4*s},{center.x-4*s-4*c,center.y+4*c-4*s},IM_COL32_WHITE);
    draw->PopClipRect();
    char label[32]{};
    if(path.empty())std::snprintf(label,sizeof(label),"No route");
    else std::snprintf(label,sizeof(label),"%s  %.1f m",nav.AvoidingDamage()?"SAFE":"RISK",Navigation::Length(path));
    if(ImGui::CalcTextSize(label).x>hi.x-lo.x && !path.empty())
        std::snprintf(label,sizeof(label),"%.1f m",Navigation::Length(path));
    draw->AddText({lo.x,hi.y+3},ink,label);
    draw->PopClipRect();
}
