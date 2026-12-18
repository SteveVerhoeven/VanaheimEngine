#pragma once
#include "PlaySession.h"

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
        const auto matrix=XMMatrixRotationQuaternion(XMVectorSet(pose.qx,pose.qy,pose.qz,pose.qw))*
            XMMatrixTranslation(pose.position.x,pose.position.y,pose.position.z)*vp;
        const auto color=id==play.selected?IM_COL32(255,255,255,255):
            s->trigger?IM_COL32(255,180,60,220):s->movable?IM_COL32(58,241,185,255):IM_COL32(95,188,255,245);
        auto project=[&](XMFLOAT3 v,ImVec2& pixel){
            XMFLOAT4 clip;
            XMStoreFloat4(&clip,XMVector3Transform(XMLoadFloat3(&v),matrix));
            if(clip.w<.001f || clip.z<0 || clip.z>clip.w)return false;
            pixel={origin.x+.5f*width*(1+clip.x/clip.w),origin.y+.5f*height*(1-clip.y/clip.w)};
            return true;
        };
        auto line=[&](XMFLOAT3 a,XMFLOAT3 b){
            ImVec2 p,q;
            if(project(a,p) && project(b,q))draw->AddLine(p,q,color,1.5f);
        };
        if(s->shape==Physics::Shape::Box){
            for(float i:{-1.f,1.f})for(float j:{-1.f,1.f}){
                line({-s->halfX,i*s->halfY,j*s->halfZ},{s->halfX,i*s->halfY,j*s->halfZ});
                line({i*s->halfX,-s->halfY,j*s->halfZ},{i*s->halfX,s->halfY,j*s->halfZ});
                line({i*s->halfX,j*s->halfY,-s->halfZ},{i*s->halfX,j*s->halfY,s->halfZ});
            }
            // Surface marks keep a close wall or a floor underfoot visible in first person.
            if(play.Bodies().Player() && !s->trigger && !s->movable){
                const auto tint=IM_COL32(95,188,255,110);
                auto stripe=[&](XMFLOAT3 a,XMFLOAT3 b){
                    ImVec2 p,q;
                    if(project(a,p) && project(b,q))draw->AddLine(p,q,tint,1.f);
                };
                for(int n=-7;n<=7;++n){
                    const float t=float(n)/8.f;
                    stripe({-s->halfX,s->halfY,t*s->halfZ},{s->halfX,s->halfY,t*s->halfZ});
                    if(s->halfY>=1.f){
                        for(float sign:{-1.f,1.f}){
                            const float z=sign*s->halfZ;
                            stripe({t*s->halfX,-s->halfY,z},{t*s->halfX,s->halfY,z});
                            stripe({-s->halfX,t*s->halfY,z},{s->halfX,t*s->halfY,z});
                        }
                    }
                }
            }
            continue;
        }
        const float h=s->shape==Physics::Shape::Capsule?s->height*.5f:0.f;
        const float r=s->radius;
        for(int i=0;i<24;++i){
            const float a=XM_2PI*float(i)/24.f,b=XM_2PI*float(i+1)/24.f;
            const float x=r*std::cos(a),z=r*std::sin(a),u=r*std::cos(b),v=r*std::sin(b);
            const float offset=i<12?h:-h;
            line({x,h,z},{u,h,v});
            if(h>0)line({x,-h,z},{u,-h,v});
            line({x,z+offset,0},{u,v+offset,0});
            line({0,z+offset,x},{0,v+offset,u});
            if(h>0 && i%6==0)line({x,-h,z},{x,h,z});
        }
    }
    draw->PopClipRect();
}
