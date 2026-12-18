#pragma once
#include "PlaySession.h"
#include "PhysicsOverlay.h"
#include "ComponentRegistry.h"

// The play surface is separate from edit tools, history and file commands.
inline bool DrawPlayControls(PlaySession& play){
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
    ImGui::TextColored(play.Paused()?ImVec4{1,.76f,.37f,1}:ImVec4{.3f,.9f,.72f,1},
        "%s",play.Paused()?"PAUSED":"PLAYING");
    ImGui::SameLine(0,18);
    const auto* player=play.Bodies().Player();
    const char* pauseLabel=player?(play.Paused()?"Resume  P":"Pause  P"):(play.Paused()?"Resume  Space":"Pause  Space");
    if(ImGui::Button(pauseLabel) || pressed(player?ImGuiKey_P:ImGuiKey_Space))
        play.Pause(!play.Paused());
    ImGui::SameLine();
    ImGui::BeginDisabled(!play.Paused());
    if(ImGui::Button("Step  F10") || pressed(ImGuiKey_F10))play.Step();
    ImGui::EndDisabled();
    ImGui::SameLine();
    const bool stop=ImGui::Button("Stop  Esc") || pressed(ImGuiKey_Escape);
    ImGui::SameLine(0,16);
    ImGui::TextDisabled("Tick %llu    %.2f s    %zu objects",play.Ticks(),play.Ticks()/60.,play.World().GetObjects().size());
    ImGui::Separator();

    const auto room=ImGui::GetContentRegionAvail();
    const float panel=(std::min)(room.x*.36f,ImGui::GetFontSize()*20.f);
    ImGui::BeginChild("Runtime viewport",{(std::max)(room.x-panel-8.f,1.f),0},false,ImGuiWindowFlags_NoScrollbar);
    if(player)ImGui::TextDisabled("WASD  Move    Shift  Sprint    Space  Jump    RMB / Q E  Look    R  Reset");
    else ImGui::TextDisabled("WASD  Move    Q / E  Turn    Click a mesh to inspect");
    const auto space=ImGui::GetContentRegionAvail();
    const float width=(std::max)(1.f,(std::min)(space.x,space.y*16.f/9.f)),height=width*9.f/16.f;
    auto pos=ImGui::GetCursorPos();
    ImGui::SetCursorPos({pos.x+(space.x-width)*.5f,pos.y+(space.y-height)*.5f});
    auto* gfx=Locator::GetGraphicsService();
    ImGui::Image(gfx->GetShaderResourceView_Game(),{width,height});
    if(play.drawColliders && play.Bodies().Count())DrawPhysicsOverlay(play,ImGui::GetItemRectMin(),width,height);
    // Keep unconsumed button edges and mouse deltas across sub-tick frames.
    const bool active=ImGui::IsItemHovered() && keys && !play.Paused() && !io.KeyCtrl && !io.KeyAlt;
    if(!active)play.input={};
    if(ImGui::IsItemHovered()){
        if(ImGui::IsMouseClicked(0)){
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
    ImGui::SameLine();
    ImGui::BeginChild("Runtime inspector",{0,0});
    ImGui::TextUnformatted("Runtime inspector");
    ImGui::TextWrapped("Changes here are discarded on Stop.");
    if(player){
        const auto v=play.Bodies().Simulation().Velocity(player->Body());
        ImGui::Text("Player   %s   %.1f m/s",player->Grounded()?"Grounded":"Airborne",std::hypot(v.x,v.z));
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
    if(selected){
        auto* t=selected->GetComponent<TransformComponent>();
        auto p=t->GetPosition();
        ImGui::TextDisabled("Position");
        ImGui::SetNextItemWidth(-1);
        if(ImGui::DragFloat3("##position",&p.x,.05f,-100000.f,100000.f,"%.2f",ImGuiSliderFlags_AlwaysClamp)){
            t->Translate(p);
            play.Bodies().SyncEdits(selected);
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
    }else ImGui::TextDisabled("Choose an object to inspect.");
    ImGui::Separator();
    ImGui::TextUnformatted("Session log");
    for(auto it=play.events.rbegin();it!=play.events.rend();++it)ImGui::TextDisabled("%s",it->c_str());
    ImGui::EndChild();
    ImGui::End();
    return stop;
}
