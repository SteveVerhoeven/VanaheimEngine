#pragma once
#include "PlaySession.h"
#include "ColliderPreview.h"

// Draw the actual scaled collider, including its world rotation, over the Play image.
inline void DrawPhysicsOverlay(PlaySession& play,ImVec2 origin,float width,float height){
    using namespace DirectX;
    auto& simulation=play.Bodies().Simulation();
    auto* camera=play.World().GetSceneCamera()->GetComponent<CameraComponent>();
    const auto vp=XMLoadFloat4x4(&camera->GetViewProjection());
    auto* draw=ImGui::GetWindowDrawList();
    draw->PushClipRect(origin,{origin.x+width,origin.y+height},true);
    unsigned count=0;
    for(const auto* obj:play.World().GetObjects()){
        const auto id=obj->ObjectId();
        if(play.Bodies().Player() && play.Bodies().Player()->Body()==id)continue;
        auto* s=simulation.GetSettings(id);
        if(!s)continue;
        if(++count>64)break;
        const auto pose=simulation.GetPose(id);
        DrawCollider(draw,vp,origin,width,height,s,pose,id==play.selected,play.Bodies().Player()!=nullptr || id==play.selected);
    }
    draw->PopClipRect();
}
