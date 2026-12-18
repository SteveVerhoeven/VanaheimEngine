#pragma once
#include "ScenePhysics.h"
#include "PhysicsBodyComponent.h"

inline void DrawCollider(ImDrawList* draw,const DirectX::XMMATRIX& vp,ImVec2 origin,float width,float height,
                         const Physics::Settings* s,const Physics::Pose& pose,bool selected,bool surfaceMarks){
    using namespace DirectX;
    const auto matrix=XMMatrixTranslation(s->offsetX,s->offsetY,s->offsetZ)*
        XMMatrixRotationQuaternion(XMVectorSet(pose.qx,pose.qy,pose.qz,pose.qw))*
        XMMatrixTranslation(pose.position.x,pose.position.y,pose.position.z)*vp;
    const auto color=selected?IM_COL32(255,255,255,255):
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
        if(surfaceMarks && !s->trigger && !s->movable){
            const auto tint=IM_COL32(95,188,255,110);
            auto stripe=[&](XMFLOAT3 a,XMFLOAT3 b){
                ImVec2 p,q;
                if(project(a,p) && project(b,q))draw->AddLine(p,q,tint,1.f);
            };
            const int divisions=s->halfZ>50.f && s->halfY<1.f?32:8;
            for(int n=1-divisions;n<divisions;++n){
                const float t=float(n)/float(divisions);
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
        return;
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

inline void DrawSelectedCollider(GameObject* obj,CameraComponent* camera,ImVec2 origin,ImVec2 size){
    if(!obj || !camera || obj->GetToBeRemoved())return;
    const auto* body=obj->GetComponent<PhysicsBodyComponent>();
    if(!body || !body->settings.enabled)return;
    auto settings=body->settings;
    Physics::Pose pose;
    if(!ScenePhysics::Describe(*obj,settings,pose))return;
    auto* draw=ImGui::GetWindowDrawList();
    draw->PushClipRect(origin,{origin.x+size.x,origin.y+size.y},true);
    DrawCollider(draw,DirectX::XMLoadFloat4x4(&camera->GetViewProjection()),origin,size.x,size.y,
                 &settings,pose,false,true);
    draw->PopClipRect();
}
