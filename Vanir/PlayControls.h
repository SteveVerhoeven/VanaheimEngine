#pragma once
#include "PlaySession.h"
#include "LiveProperties.h"
#include "PhysicsOverlay.h"
#include "StationMap.h"
#include "ComponentRegistry.h"
#include <cstdio>
#include "AudioPreview.h"

#include "Runtime/MissionHUD.h"

// The play surface is separate from edit tools, history and file commands.
inline bool DrawPlayControls(PlaySession& play,LiveProperties& edits,bool mission,ImVec2* applyPoint=nullptr){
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
    DrawMissionHUD(play,width,height,mission,mission?"Enter to replay    /    Esc to edit":"Esc to stop    /    Play to replay after Stop");
    // Keep unconsumed button edges and mouse deltas across sub-tick frames.
    const bool active=!finished && ImGui::IsItemHovered() && keys && !play.Paused() && !io.KeyCtrl && !io.KeyAlt;
    if(!active)play.input={};
    if(ImGui::IsItemHovered()){
        if(!mission && ImGui::IsMouseClicked(0)){
            const auto corner=ImGui::GetItemRectMin();
            play.Inspect(gfx->Pick((io.MousePos.x-corner.x)/width,(io.MousePos.y-corner.y)/height));
        }
        if(active){
            ReadMissionInput(play);
        }
    }
    ImGui::EndChild();
    if(mission){ImGui::End();return stop;}
    const auto& actions=play.Bodies().Actions();
    const auto& health=play.Bodies().Health();
    ImGui::SameLine();
    ImGui::BeginChild("Runtime inspector",{0,0});
    ImGui::TextUnformatted("Runtime inspector");
    AudioPreview::Draw(play.audio);
    if(actions.HasObjective())ImGui::TextWrapped("%s",ObjectiveHint(play).c_str());
    if(health.Enabled()){
        ImGui::Text("Health  %d / %d    Deaths  %u",health.Current(),health.Maximum(),health.Deaths());
        ImGui::Text("Respawn  %s",health.Checkpoint()?"Checkpoint":"Start");
    }
    ImGui::TextWrapped("Stop discards unapplied edits.");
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
    ImGui::BeginChild("Play objects",{0,(std::max)(55.f,room.y*.23f)},true);
    GameObject* selected=nullptr;
    for(auto* obj:play.World().GetObjects()){
        ImGui::PushID(obj);
        auto label=obj->GetComponent<NameComponent>()->GetName();
        if(edits.Pending(obj->ObjectId()))label+="  *";
        if(ImGui::Selectable(label.c_str(),play.selected==obj->ObjectId()))
            play.Inspect(obj);
        ImGui::PopID();
        if(play.selected==obj->ObjectId())selected=obj;
    }
    ImGui::EndChild();
    if(selected && !finished){
        ImGui::PushID(selected);
        ImGui::Separator();
        ImGui::TextWrapped("%s",selected->GetComponent<NameComponent>()->GetName().c_str());
        if(selected->locked){ImGui::SameLine();ImGui::TextDisabled("Locked");}
        ImGui::BeginDisabled(selected->locked);
        auto* t=selected->GetComponent<TransformComponent>();
        auto p=t->GetPosition();
        ImGui::TextDisabled("Local position");
        ImGui::SetNextItemWidth(-1);
        if(ImGui::DragFloat3("##position",&p.x,.05f,-100000.f,100000.f,"%.2f",ImGuiSliderFlags_AlwaysClamp))
            edits.Position(play,*selected,p);
        auto& simulation=play.Bodies().Simulation();
        auto* body=simulation.GetSettings(play.selected);
        if(selected->HasComponent<ModelComponent>()){
            bool visible=selected->GetComponent<RenderComponent>()->GetCanRenderComponent();
            if(ImGui::Checkbox("Render mesh",&visible))edits.Visible(*selected,visible);
        }
        if(auto* spin=selected->GetComponent<SpinComponent>();spin && (!body || !body->movable)){
            bool enabled=spin->enabled;
            auto speed=spin->degreesPerSecond;
            bool changed=ImGui::Checkbox("Spin",&enabled);
            ImGui::SameLine();
            ImGui::SetNextItemWidth(-1);
            changed|=ImGui::DragFloat("##speed",&speed,1.f,-720.f,720.f,"%.1f deg/s",ImGuiSliderFlags_AlwaysClamp);
            if(changed)edits.Spin(play,*selected,enabled,speed);
        }
        bool pending=edits.Pending(play.selected);
        ImGui::BeginDisabled(!pending);
        if(ImGui::Button("Apply to scene")){
            auto& source=*Locator::GetSceneManagerService()->GetActiveGameScene();
            if(!edits.Apply(source,play))ImGui::OpenPopup("Apply unavailable");
        }
        if(applyPoint){
            auto a=ImGui::GetItemRectMin();
            *applyPoint={a.x+12,a.y+8};
        }
        if(ImGui::IsItemHovered())ImGui::SetTooltip("Keep only your edits to this object. Undo in the editor after Stop.");
        ImGui::EndDisabled();
        ImGui::EndDisabled();
        if(ImGui::BeginPopup("Apply unavailable")){
            ImGui::TextUnformatted("The source changed or is locked.");
            ImGui::EndPopup();
        }
        if(edits.Applied(play.selected)){
            ImGui::SameLine();ImGui::TextColored({.36f,.91f,.74f,1},"Applied");
        }else if(edits.Pending(play.selected)){
            ImGui::SameLine();ImGui::TextDisabled("Preview");
        }
        ImGui::Text("Yaw  %.1f deg",DirectX::XMConvertToDegrees(t->GetLocalRotationRadians().y));
        if(body){
            const auto v=simulation.Velocity(play.selected);
            ImGui::Text("Body %llu   %s",play.selected,body->movable?"Dynamic":"Static");
            ImGui::Text("Velocity  %.2f  %.2f  %.2f",v.x,v.y,v.z);
        }
        ImGui::PopID();
    }else if(!finished)ImGui::TextDisabled("Choose an object to inspect.");
    ImGui::Separator();
    ImGui::TextUnformatted("Session log");
    for(auto it=play.events.rbegin();it!=play.events.rend();++it)ImGui::TextDisabled("%s",it->c_str());
    ImGui::EndChild();
    ImGui::End();
    return stop;
}
