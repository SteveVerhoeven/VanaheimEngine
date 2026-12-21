#pragma once
#include "DiagnosticGeometry.h"
#include "LightComponent.h"
#include "ControlHelp.h"
#include <cstdio>

namespace LightPreview {
inline bool enabled=false;
inline int slot=-1; // -1 all resolved slots; Capacity selects the sun

// Read exactly the lights passed to the renderer, including legacy scene slots.
// Directional shader vectors point towards the sun; arrows indicate emitted rays.
inline void Draw(Scene& scene,const DirectX::XMMATRIX& vp,ImVec2 origin,ImVec2 size){
    using namespace DirectX;
    const bool probe=ControlHelp::Smoke() && (ImGui::GetFrameCount()==10 || ImGui::GetFrameCount()==11);
    if(!enabled && !probe)return;
    const auto lights=scene.ResolveLighting();
    const int filter=probe?(ImGui::GetFrameCount()==11?0:-1):slot;
    auto* painter=ImGui::GetWindowDrawList();
    unsigned lines=0,spots=0,points=0,suns=0;
    auto project=[&](FXMVECTOR world,ImVec2& pixel){
        XMFLOAT4 q;
        XMStoreFloat4(&q,XMVector4Transform(XMVectorSetW(world,1),vp));
        if(!std::isfinite(q.w) || q.w<.001f || q.z<0 || q.z>q.w)return false;
        pixel={origin.x+.5f*size.x*(1+q.x/q.w),origin.y+.5f*size.y*(1-q.y/q.w)};
        return std::isfinite(pixel.x) && std::isfinite(pixel.y);
    };
    auto line=[&](FXMVECTOR a,FXMVECTOR b,ImU32 color,float thickness=1.5f){
        ImVec2 p,q;
        if(project(a,p) && project(b,q)){
            painter->AddLine(p,q,color,thickness);++lines;
        }
    };
    auto label=[&](FXMVECTOR at,const char* text,ImU32 color){
        ImVec2 p;
        if(project(at,p)){
            painter->AddCircleFilled(p,3.f,color);
            painter->AddText({p.x+5,p.y-7},color,text);
        }
    };
    const ImU32 warm=IM_COL32(255,199,83,225),blue=IM_COL32(123,221,255,225);
    auto circle=[&](FXMVECTOR center,FXMVECTOR u,FXMVECTOR v,float radius,ImU32 color){
        for(int i=0;i<32;++i){
            const auto pt=[&](int n){
                const float a=XM_2PI*n/32.f;
                return center+radius*(u*std::cos(a)+v*std::sin(a));
            };
            line(pt(i),pt(i+1),color);
        }
    };
    auto arrow=[&](FXMVECTOR start,FXMVECTOR axis,FXMVECTOR side,float length,ImU32 color){
        const auto tip=start+axis*length;
        line(start,tip,color,2.f);
        line(tip,tip-axis*length*.15f+side*length*.075f,color,2.f);
        line(tip,tip-axis*length*.15f-side*length*.075f,color,2.f);
    };
    painter->PushClipRect(origin,{origin.x+size.x,origin.y+size.y},true);
    std::string detail;
    for(int index=0;index<LightingSettings::Capacity;++index){
        if(filter>=0 && filter!=index)continue;
        const auto& lamp=lights.lights[index];
        if(!(lamp.intensity>0 && lamp.radius>0) || !std::isfinite(lamp.radius))continue;
        const auto center=XMVectorSet(lamp.position[0],lamp.position[1],lamp.position[2],1);
        const float range=lamp.radius;
        char text[64]{};
        if(lamp.coneCosine<0){
            ++points;
            const auto x=XMVectorSet(1,0,0,0),y=XMVectorSet(0,1,0,0),z=XMVectorSet(0,0,1,0);
            circle(center,x,y,range,blue);circle(center,x,z,range,blue);circle(center,y,z,range,blue);
            std::snprintf(text,sizeof(text),"Point %.1f m",range);
            detail="Slot "+std::to_string(index+1)+" | "+text;
            if(filter>=0)label(center,text,blue);
        }else{
            const auto direction=XMVectorSet(lamp.direction[0],lamp.direction[1],lamp.direction[2],0);
            if(!(XMVectorGetX(XMVector3LengthSq(direction))>1.e-10f) || !(lamp.coneCosine<=1.f))continue;
            ++spots;
            const auto axis=XMVector3Normalize(direction);
            const auto u=XMVector3Normalize(XMVector3Cross(axis,
                std::abs(XMVectorGetY(axis))>.95f?XMVectorSet(1,0,0,0):XMVectorSet(0,1,0,0)));
            const auto v=XMVector3Cross(axis,u);
            const auto section=DiagnosticGeometry::SpotBoundary(range,lamp.coneCosine);
            const auto end=center+axis*section.axial;
            circle(end,u,v,section.radius,warm);
            for(const auto& side:{u,XMVectorNegate(u),v,XMVectorNegate(v)}){
                line(center,end+side*section.radius,warm);
                // Spherical cap at the shader's radial range, not a flat cylinder.
                const float angle=std::acos(lamp.coneCosine);
                for(int i=0;i<8;i++){
                    const auto pt=[&](int n){const float a=angle*n/8.f;
                        return center+range*(axis*std::cos(a)+side*std::sin(a));};
                    line(pt(i),pt(i+1),warm);
                }
            }
            arrow(center,axis,u,range,warm);
            std::snprintf(text,sizeof(text),"Spot %.1f m / %.0f deg",range,2*XMConvertToDegrees(std::acos(lamp.coneCosine)));
            detail="Slot "+std::to_string(index+1)+" | "+text;
            if(filter>=0)label(center,text,warm);
        }
    }
    const auto sun=XMVectorSet(-lights.direction[0],-lights.direction[1],-lights.direction[2],0);
    if((filter<0 || filter==LightingSettings::Capacity) && lights.intensity>0 && XMVectorGetX(XMVector3LengthSq(sun))>1.e-10f){
        const auto axis=XMVector3Normalize(sun);
        const auto side=XMVector3Normalize(XMVector3Cross(axis,
            std::abs(XMVectorGetY(axis))>.95f?XMVectorSet(1,0,0,0):XMVectorSet(0,1,0,0)));
        // Prefer the active authored directional object over the legacy shadow anchor.
        auto anchor=XMVectorSet(lights.shadowCenter[0],lights.shadowCenter[1],lights.shadowCenter[2],1);
        for(auto* obj:scene.GetObjects()){
            const auto* lamp=obj->GetComponent<LightComponent>();
            if(!lamp || lamp->data.type!=LightProperties::Directional || !lamp->data.enabled || obj->Hidden() || obj->GetToBeRemoved())continue;
            const auto world=obj->GetComponent<TransformComponent>()->WorldNow();
            if(XMVectorGetX(XMVector3LengthSq(world.r[2]))<1.e-10f)continue;
            anchor=world.r[3];break;
        }
        arrow(anchor,axis,side,4.f,warm);if(filter>=0)label(anchor,"Sun direction",warm);
        detail="Directional sun | emission direction";++suns;
    }
    const auto summary=filter<0?"Resolved lights: "+std::to_string(points)+" point / "+std::to_string(spots)+" spot / "+
        std::to_string(suns)+" sun":detail.empty()?"Selected light slot is inactive":detail;
    const auto textSize=ImGui::CalcTextSize(summary.c_str());
    const ImVec2 note{origin.x+(std::max)(6.f,(size.x-textSize.x-12)*.5f),origin.y+6};
    painter->AddRectFilled(note,{note.x+textSize.x+12,note.y+textSize.y+8},IM_COL32(12,21,30,235),4.f);
    painter->AddText({note.x+6,note.y+4},warm,summary.c_str());
    painter->PopClipRect();
    if(probe){
        const bool ok=lines>0 && (filter<0?(points>0 && spots>0 && suns==1):(points==0 && spots==1 && suns==0));
        std::ofstream(ok?"smoke-s14-lights.txt":"smoke-errors.txt",std::ios::app)
            <<ImGui::GetFrameCount()<<" point="<<points<<" spot="<<spots<<" sun="<<suns<<" lines="<<lines<<" ok="<<ok<<std::endl;
    }
}
}
