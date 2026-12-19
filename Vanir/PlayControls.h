#pragma once
#include "PlaySession.h"
#include "PhysicsOverlay.h"
#include "StationMap.h"
#include "ComponentRegistry.h"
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
    const bool guide=path.size()>1 && Navigation::Distance(path.front(),path[1])>.35f && actions.Focus()!=actions.Target();
    if(guide){goal.x=path[1].x;goal.z=path[1].z;}
    const auto p=world.GetPose(motor->Body()).position;
    const float x=goal.x-p.x,z=goal.z-p.z;
    const float c=std::cos(motor->Yaw()),s=std::sin(motor->Yaw());
    const float forward=x*s+z*c,side=x*c-z*s;
    const char* direction=forward<0?"Behind":std::abs(side)<.35f?"Ahead":side>0?"Right":"Left";
    char suffix[64]{};
    std::snprintf(suffix,sizeof(suffix),"    %s%s  %.1f m",guide?"Next  ":"",direction,std::hypot(x,z));
    return label+suffix;
}

// The play surface is separate from edit tools, history and file commands.
inline bool DrawPlayControls(PlaySession& play,bool mission=false){
    auto* viewport=ImGui::GetMainViewport();
    ImGui::SetNextWindowViewport(viewport->ID);
    ImGui::SetNextWindowPos(viewport->WorkPos);
    ImGui::SetNextWindowSize(viewport->WorkSize);
    ImGui::Begin("DockSpace",nullptr,ImGuiWindowFlags_NoDecoration|ImGuiWindowFlags_NoMove|
        ImGuiWindowFlags_NoDocking|ImGuiWindowFlags_NoBringToFrontOnFocus);
    ImGui::DockSpace(ImGui::GetID("MyDockSpace"),{0,0},ImGuiDockNodeFlags_KeepAliveOnly);
    const auto& io=ImGui::GetIO();
    const bool keys=!io.WantTextInput && !ImGui::IsAnyItemActive();
    const auto pressed=[keys](ImGuiKey key){return keys && ImGui::IsKeyPressed(key,false);};
    const bool finished=play.Complete();
    if(mission){
        ImGui::TextColored(ImVec4{.99f,.64f,.25f,1},"COLDWATCH    /    SIGNAL 07");
        ImGui::SameLine(0,24);
    }
    ImGui::TextColored(!finished && play.Paused()?ImVec4{1,.76f,.37f,1}:ImVec4{.3f,.9f,.72f,1},
        "%s",finished?"COMPLETE":play.Paused()?"PAUSED":"PLAYING");
    ImGui::SameLine(0,18);
    const auto* player=play.Bodies().Player();
    const char* pauseLabel=player?(play.Paused()?"Resume  P":"Pause  P"):(play.Paused()?"Resume  Space":"Pause  Space");
    ImGui::BeginDisabled(finished);
    if(ImGui::Button(pauseLabel) || pressed(player?ImGuiKey_P:ImGuiKey_Space))
        play.Pause(!play.Paused());
    if(!mission){
        ImGui::SameLine();
        ImGui::BeginDisabled(!play.Paused());
        if(ImGui::Button("Step  F10") || pressed(ImGuiKey_F10))play.Step();
        ImGui::EndDisabled();
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    const bool stop=ImGui::Button(mission?"Editor  Esc":"Stop  Esc") || pressed(ImGuiKey_Escape);
    ImGui::SameLine(0,16);
    if(mission)ImGui::TextDisabled("%.1f s",play.Ticks()/60.);
    else ImGui::TextDisabled("Tick %llu    %.2f s    %zu objects",play.Ticks(),play.Ticks()/60.,play.World().GetObjects().size());
    if(play.navigation.Enabled() && !finished){
        ImGui::SameLine();
        if(ImGui::Button(play.navigation.showMap?"Hide map  N":"Map  N") || pressed(ImGuiKey_N))
            play.navigation.showMap=!play.navigation.showMap;
    }
    if(play.audio.Enabled()){
        auto& sound=play.audio;
        ImGui::SameLine();
        if(ImGui::Button(!sound.Available()?"Audio offline":sound.muted?"Muted":"Audio"))
            ImGui::OpenPopup("Station mixer");
        if(ImGui::BeginPopup("Station mixer")){
            if(!sound.Available())ImGui::TextDisabled("No output. Check your device and restart Play.");
            ImGui::Checkbox("Mute",&sound.muted);
            ImGui::SliderFloat("Effects",&sound.effects,0.f,1.f,"%.2f",ImGuiSliderFlags_AlwaysClamp);
            ImGui::SliderFloat("Ambience",&sound.ambience,0.f,1.f,"%.2f",ImGuiSliderFlags_AlwaysClamp);
            ImGui::SliderFloat("Music",&sound.music,0.f,1.f,"%.2f",ImGuiSliderFlags_AlwaysClamp);
            ImGui::EndPopup();
        }
    }
    ImGui::Separator();

    const auto room=ImGui::GetContentRegionAvail();
    const float panel=mission?0.f:(std::min)(room.x*.36f,ImGui::GetFontSize()*20.f);
    ImGui::BeginChild("Runtime viewport",{(std::max)(room.x-panel-8.f,1.f),0},false,ImGuiWindowFlags_NoScrollbar);
    if(mission)ImGui::TextWrapped("Recover both fuses and restore the rail signal.    WASD move    RMB look    F use    Space jump    Shift sprint");
    else if(player)ImGui::TextDisabled("WASD Move   Shift Sprint   Space Jump   RMB / Q E Look   F Use   R Reset");
    else ImGui::TextDisabled("WASD  Move    Q / E  Turn    Click a mesh to inspect");
    const auto space=ImGui::GetContentRegionAvail();
    const float width=(std::max)(1.f,(std::min)(space.x,space.y*16.f/9.f)),height=width*9.f/16.f;
    auto pos=ImGui::GetCursorPos();
    ImGui::SetCursorPos({pos.x+(space.x-width)*.5f,pos.y+(space.y-height)*.5f});
    auto* gfx=Locator::GetGraphicsService();
    ImGui::Image(gfx->GetShaderResourceView_Game(),{width,height});
    if(play.drawColliders && play.Bodies().Count())DrawPhysicsOverlay(play,ImGui::GetItemRectMin(),width,height);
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
            banner(mission?"Enter to replay    /    Esc to edit":"Esc to stop    /    F5 to replay after Stop",cy+gap);
        }else{
            if(actions.HasObjective())banner(ObjectiveHint(play),corner.y+height*.73f);
            banner(actions.Prompt(),cy+22);
            if(play.Ticks()<play.noticeUntil)banner(play.notice,corner.y+height*.86f);
        }
        draw->PopClipRect();
    }
    // Keep unconsumed button edges and mouse deltas across sub-tick frames.
    const bool active=!finished && ImGui::IsItemHovered() && keys && !play.Paused() && !io.KeyCtrl && !io.KeyAlt;
    if(!active)play.input={};
    if(ImGui::IsItemHovered()){
        if(!mission && ImGui::IsMouseClicked(0)){
            const auto corner=ImGui::GetItemRectMin();
            play.Inspect(gfx->Pick((io.MousePos.x-corner.x)/width,(io.MousePos.y-corner.y)/height));
        }
        if(active){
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
    }
    ImGui::EndChild();
    if(mission){ImGui::End();return stop;}
    ImGui::SameLine();
    ImGui::BeginChild("Runtime inspector",{0,0});
    ImGui::TextUnformatted("Runtime inspector");
    if(actions.HasObjective())ImGui::TextWrapped("%s",ObjectiveHint(play).c_str());
    if(health.Enabled()){
        ImGui::Text("Health  %d / %d    Deaths  %u",health.Current(),health.Maximum(),health.Deaths());
        ImGui::Text("Respawn  %s",health.Checkpoint()?"Checkpoint":"Start");
    }
    ImGui::TextWrapped("Changes here are discarded on Stop.");
    if(player){
        const auto v=play.Bodies().Simulation().Velocity(player->Body());
        ImGui::Text("Player   %s   %.1f m/s",player->Grounded()?"Grounded":"Airborne",std::hypot(v.x,v.z));
    }
    if(!actions.Empty()){
        if(player)ImGui::Text("Items collected   %u",actions.Collected());
        else ImGui::TextWrapped("Add a Player controller to use interactions.");
    }
    if(const auto* agent=play.Keeper())
        ImGui::Text("Signal Keeper   %s",agent->Label());
    if(play.navigation.Enabled()){
        ImGui::Checkbox("Navigation cells",&play.navigation.showCells);
        ImGui::SameLine();
        ImGui::TextDisabled("%zu cells",play.navigation.Surface().Count());
        if(!play.navigation.Surface().Count())ImGui::TextWrapped("Navigation requires a flat station deck and static boxes.");
    }
    if(play.Bodies().MissingStaticSupport())
        ImGui::TextWrapped("No solid static collider. Stop and select a floor mesh, then choose Make solid floor.");
    if(play.Bodies().Count()){
        ImGui::Checkbox("Show colliders",&play.drawColliders);
        ImGui::SameLine();
        ImGui::TextDisabled("%zu bodies",play.Bodies().Count());
        if(play.drawColliders)ImGui::TextWrapped("Blue static / Green dynamic / Amber trigger / White selected");
        if(play.drawColliders && play.Bodies().Count()>64)ImGui::TextDisabled("Showing first 64 bodies");
    }
    ImGui::BeginChild("Play objects",{0,(std::max)(55.f,room.y*.32f)},true);
    GameObject* selected=nullptr;
    for(auto* obj:play.World().GetObjects()){
        ImGui::PushID(obj);
        if(ImGui::Selectable(obj->GetComponent<NameComponent>()->GetName().c_str(),play.selected==obj->ObjectId()))
            play.Inspect(obj);
        ImGui::PopID();
        if(play.selected==obj->ObjectId())selected=obj;
    }
    ImGui::EndChild();
    if(selected && !finished){
        auto* t=selected->GetComponent<TransformComponent>();
        auto p=t->GetPosition();
        ImGui::TextDisabled("Position");
        ImGui::SetNextItemWidth(-1);
        if(ImGui::DragFloat3("##position",&p.x,.05f,-100000.f,100000.f,"%.2f",ImGuiSliderFlags_AlwaysClamp)){
            t->Translate(p);
            play.Bodies().SyncEdits(selected);
            play.navigation.Rebuild(play.World(),play.Bodies());
            play.FollowPlayer();
            play.World().FixedUpdate(0.f);
        }
        ImGui::Text("Yaw  %.1f deg",DirectX::XMConvertToDegrees(t->GetLocalRotationRadians().y));
        auto& simulation=play.Bodies().Simulation();
        auto* body=simulation.GetSettings(play.selected);
        if(body){
            const auto v=simulation.Velocity(play.selected);
            ImGui::Text("Body %llu   %s",play.selected,body->movable?"Dynamic":"Static");
            ImGui::Text("Velocity  %.2f  %.2f  %.2f",v.x,v.y,v.z);
        }
        if(auto* spin=selected->GetComponent<SpinComponent>();spin && (!body || !body->movable)){
            ImGui::Checkbox("Spin",&spin->enabled);
            ImGui::SetNextItemWidth(-1);
            ImGui::DragFloat("##speed",&spin->degreesPerSecond,1.f,-720.f,720.f,"%.1f deg/s",ImGuiSliderFlags_AlwaysClamp);
        }
    }else if(!finished)ImGui::TextDisabled("Choose an object to inspect.");
    ImGui::Separator();
    ImGui::TextUnformatted("Session log");
    for(auto it=play.events.rbegin();it!=play.events.rend();++it)ImGui::TextDisabled("%s",it->c_str());
    ImGui::EndChild();
    ImGui::End();
    return stop;
}
