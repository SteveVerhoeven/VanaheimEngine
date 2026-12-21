#include "VanirPCH.h"
#include "CameraTools.h"
#include "LightPreview.h"
#include "ControlHelp.h"
#include <cmath>

namespace CameraTools {
using namespace DirectX;
bool Align(GameObject& target,GameObject& eye){
    if(target.locked)return false;
    auto* lens=target.GetComponent<CameraComponent>();
    auto* source=eye.GetComponent<CameraComponent>();
    if(!lens || !source)return false;
    auto* transform=target.GetComponent<TransformComponent>();
    auto* view=eye.GetComponent<TransformComponent>();
    if(auto* parent=target.Parent()){
        const auto inverse=XMMatrixInverse(nullptr,parent->GetComponent<TransformComponent>()->WorldNow());
        if(!transform->SetFromMatrix(view->WorldNow()*inverse))return false;
    }else{
        transform->SetLocalPosition(view->GetPosition());
        transform->SetLocalRotation(view->GetLocalRotationRadians());
    }
    lens->SetNear(source->GetNear());
    lens->SetFar(source->GetFar());
    lens->SetFOV(source->GetFOV_Radians());
    lens->SetOrthoHeight(source->OrthoHeight());
    lens->SetUpdateFlags(VIEW|VIEWPROJECTION|VIEWINVERSE|VIEWPROJECTIONINVERSE);
    return true;
}

bool Draw(Scene& scene,InspectorUI& panel,ImVec2 origin,ImVec2 size,bool click){
    auto* draw=ImGui::GetWindowDrawList();
    const auto mouse=ImGui::GetMousePos();
    draw->PushClipRect(origin,{origin.x+size.x,origin.y+size.y},true);
    const auto vp=XMLoadFloat4x4(&Locator::GetSceneCameraService()->GetViewProjection());
    LightPreview::Draw(scene,vp,origin,size);
    auto project=[&](FXMVECTOR world,ImVec2& pixel){
        XMFLOAT4 q;
        XMStoreFloat4(&q,XMVector4Transform(world,vp));
        if(!(q.w>.001f && q.z>=0 && q.z<=q.w))return false;
        pixel={origin.x+.5f*size.x*(1+q.x/q.w),origin.y+.5f*size.y*(1-q.y/q.w)};
        return true;
    };
    GameObject* hit=nullptr;
    float nearest=15.f*15.f;
    for(auto* obj:scene.GetObjects()){
        auto* lens=obj->GetComponent<CameraComponent>();
        if(!lens || obj->Hidden() || obj->GetToBeRemoved())continue;
        const auto world=XMLoadFloat4x4(&lens->GetViewInverse());
        ImVec2 center;
        const bool visible=project(world.r[3],center);
        const bool selected=panel.Selected(obj);
        const auto color=selected?IM_COL32(255,192,69,255):
            lens->activeInGame?IM_COL32(88,232,174,255):IM_COL32(133,205,255,255);
        if(selected || lens->activeInGame){
            const auto projection=lens->GetProjection();
            // Limit the display distance for long lenses without changing the lens.
            const float depth=(std::min)(lens->GetFar(),lens->GetNear()+3.f);
            ImVec2 points[8]{};
            bool valid[8]{};
            for(int i=0;i<8;i++){
                const float z=i<4?lens->GetNear():depth;
                const float extent=lens->OrthoHeight()>0?1.f:z;
                auto p=XMVectorSet((i%4==0 || i%4==3?-extent:extent)/projection._11,
                    (i%4<2?-extent:extent)/projection._22,z,1);
                valid[i]=project(XMVector4Transform(p,world),points[i]);
            }
            auto edge=[&](int a,int b){
                if(valid[a] && valid[b])draw->AddLine(points[a],points[b],color,1.5f);
            };
            for(int i=0;i<4;i++){
                const int next=(i+1)%4;
                edge(i,next);edge(i+4,next+4);edge(i,i+4);
            }
        }
        if(!visible)continue;
        const float dx=mouse.x-center.x,dy=mouse.y-center.y;
        if(dx*dx+dy*dy<nearest){hit=obj;nearest=dx*dx+dy*dy;}
        const float x=center.x,y=center.y;
        draw->AddRectFilled({x-12,y-8},{x+12,y+8},IM_COL32(14,24,34,234),3);
        draw->AddRect({x-12,y-8},{x+5,y+8},color,3);
        draw->AddTriangleFilled({x+5,y},{x+12,y-6},{x+12,y+6},color);
        draw->AddCircle(center,3.f,color);
        if(selected || lens->activeInGame){
            char label[80]{};
            if(lens->OrthoHeight()>0)sprintf_s(label,"%sOrtho  %.1f m",lens->activeInGame?"ACTIVE   ":"",lens->OrthoHeight());
            else sprintf_s(label,"%s%.1f deg",lens->activeInGame?"ACTIVE   ":"",lens->GetFOV_Degrees());
            draw->AddText({x-13,y+10},color,label);
        }
    }
    draw->PopClipRect();
    if(!hit || !click || panel.Selected(hit))return false;
    panel.Select(hit,ImGui::GetIO().KeyCtrl);
    return true;
}
}
