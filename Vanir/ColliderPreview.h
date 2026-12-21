#pragma once
#include "ScenePhysics.h"
#include "PhysicsBodyComponent.h"
#include "PlayerControllerComponent.h"
#include "DiagnosticGeometry.h"
#include "ControlHelp.h"
#include "Scene.h"
#include "Locator.h"
#include "SceneManager.h"

namespace ColliderPreview { inline bool all=false; }

inline unsigned DrawCollider(ImDrawList* draw,const DirectX::XMMATRIX& vp,ImVec2 origin,float width,float height,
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
    unsigned lines=0;
    auto line=[&](XMFLOAT3 a,XMFLOAT3 b){
        ImVec2 p,q;
        if(project(a,p) && project(b,q)){draw->AddLine(p,q,color,1.5f);++lines;}
    };
    DiagnosticGeometry::Collider(*s,[&](Physics::Vec3 a,Physics::Vec3 b){
        line({a.x,a.y,a.z},{b.x,b.y,b.z});
    });
    if(s->shape==Physics::Shape::Box){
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
    }
    return lines;
}

inline void DrawSelectedCollider(GameObject* obj,CameraComponent* camera,ImVec2 origin,ImVec2 size){
    if(!camera)return;
    const bool probe=ControlHelp::Smoke() && ImGui::GetFrameCount()>=27 && ImGui::GetFrameCount()<=29;
    const bool all=ColliderPreview::all || probe;
    auto* scene=Locator::GetSceneManagerService()->GetActiveGameScene();
    if(!scene)return;
    auto* draw=ImGui::GetWindowDrawList();
    const auto vp=DirectX::XMLoadFloat4x4(&camera->GetViewProjection());
    unsigned bodies=0,lines=0,invalid=0,matched=0;
    draw->PushClipRect(origin,{origin.x+size.x,origin.y+size.y},true);
    for(auto* candidate:scene->GetObjects()){
        if(!candidate || candidate->GetToBeRemoved() || (!all && candidate!=obj))continue;
        const auto* body=candidate->GetComponent<PhysicsBodyComponent>();
        const auto* player=candidate->GetComponent<PlayerControllerComponent>();
        const bool controlled=player && player->enabled;
        if(!controlled && (!body || !body->settings.enabled))continue;
        auto settings=controlled?Physics::CharacterMotor::Capsule():body->settings;
        Physics::Pose pose;
        if(!ScenePhysics::Describe(*candidate,settings,pose)){++invalid;continue;}
        if(++bodies>256)continue;
        if(probe){
            // Isolate each body so the ray cannot hit a neighbour. The
            // drawn topmost point must agree with the solver's surface.
            using namespace DirectX;
            Physics::World solver;
            const auto rotation=XMMatrixRotationQuaternion(XMVectorSet(pose.qx,pose.qy,pose.qz,pose.qw));
            const float top=settings.shape==Physics::Shape::Box?settings.halfY:
                settings.radius+(settings.shape==Physics::Shape::Capsule?settings.height*.5f:0.f);
            const auto worldPoint=[&](float y){
                XMFLOAT3 point;
                XMStoreFloat3(&point,XMVector3TransformNormal(XMVectorSet(settings.offsetX,settings.offsetY+y,settings.offsetZ,0),rotation));
                return Physics::Vec3{point.x+pose.position.x,point.y+pose.position.y,point.z+pose.position.z};
            };
            if(solver.Add(1,settings,pose)){
                auto hit=solver.Raycast(worldPoint(top+1),worldPoint(0),65535,0,true);
                if(hit && std::abs(hit->fraction*(top+1)-1.f)<.015f)++matched;
            }
        }
        lines+=DrawCollider(draw,vp,origin,size.x,size.y,&settings,pose,candidate==obj,
                            !all || candidate==obj);
    }
    if(all){
        const auto label="Colliders: "+std::to_string((std::min)(bodies,256u))+"/"+std::to_string(bodies)+
            "  |  invalid: "+std::to_string(invalid);
        const char* legend="Static / Dynamic / Trigger / Selected";
        const float h=ImGui::GetFontSize();
        const float w=(std::min)(size.x-8,(std::max)(ImGui::CalcTextSize(label.c_str()).x,ImGui::CalcTextSize(legend).x)+12);
        const ImVec2 at{origin.x+4,origin.y+size.y-2*h-12};
        if(w>12 && size.y>2*h+16){
            draw->AddRectFilled(at,{at.x+w,at.y+2*h+8},IM_COL32(12,21,30,235),4.f);
            draw->AddText({at.x+6,at.y+3},IM_COL32_WHITE,label.c_str());
            const char* words[]={"Static","Dynamic","Trigger","Selected"};
            const ImU32 colors[]={IM_COL32(95,188,255,255),IM_COL32(58,241,185,255),IM_COL32(255,180,60,255),IM_COL32_WHITE};
            float x=at.x+6;
            for(int i=0;i<4;i++){
                draw->AddText({x,at.y+h+3},colors[i],words[i]);
                x+=ImGui::CalcTextSize(words[i]).x+10;
            }
        }
    }
    draw->PopClipRect();
    if(probe){
        // The blockout smoke fixture has seven persisted collider shapes.
        const bool passed=bodies==7 && matched==bodies && invalid==0 && lines>0;
        std::ofstream(passed?"smoke-s14-collider.txt":"smoke-errors.txt",std::ios::app)
            <<ImGui::GetFrameCount()<<" bodies="<<bodies<<" lines="<<lines<<" invalid="<<invalid<<" matched="<<matched<<" ok="<<passed<<std::endl;
    }
}
