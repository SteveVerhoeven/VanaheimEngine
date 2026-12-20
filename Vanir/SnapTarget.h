#pragma once
#include "Mesh.h"
#include "Scene.h"
#include "PrimitiveGeometry.h"
#include <cfloat>

namespace SnapTarget {
using namespace DirectX;
enum Mode { Grid,Surface,Vertex };

inline XMFLOAT3 GridOffset(const XMFLOAT3& anchor,const XMFLOAT3& delta,float step,int axis){
    auto align=[&](float start,float move,int i){
        const bool free=axis==3 || axis==i || (axis>=4 && (i==axis-4 || i==(axis-3)%3));
        return free?Blockout::Snap(start+move,step)-start:0.f;
    };
    return {align(anchor.x,delta.x,0),align(anchor.y,delta.y,1),align(anchor.z,delta.z,2)};
}

inline void Ray(CameraComponent& camera,const XMFLOAT3& eye,float u,float v,XMVECTOR& start,XMVECTOR& direction){
    const auto inverse=XMMatrixInverse(nullptr,XMLoadFloat4x4(&camera.GetViewProjection()));
    const auto point=XMVector3TransformCoord(XMVectorSet(2*u-1,1-2*v,.5f,1),inverse);
    start=camera.OrthoHeight()>0?XMVector3TransformCoord(XMVectorSet(2*u-1,1-2*v,0,1),inverse):XMLoadFloat3(&eye);
    direction=XMVector3Normalize(XMVectorSubtract(point,start));
}

// The moving objects may cover the destination in the ID buffer. Cull by
// bounds, skip the moving branches, then rank exact face hits before choosing
// a vertex. Never approximate an unsupported mesh with its bounding box.
inline bool Closest(const Scene& scene,const InspectorUI& panel,const XMVECTOR& start,
                    const XMVECTOR& ray,bool vertex,XMFLOAT3& point){
    float nearest=FLT_MAX;
    GameObject* found=nullptr;
    for(auto* obj:scene.GetObjects()){
        if(obj->Hidden() || obj->GetToBeRemoved() || !obj->GetComponent<RenderComponent>()->GetCanRenderComponent())continue;
        bool moving=false;
        for(auto* node=obj;node;node=node->Parent())if(panel.Selected(node)){moving=true;break;}
        if(moving)continue;
        auto* model=obj->GetComponent<ModelComponent>();
        auto* mesh=model?model->GetMesh():nullptr;
        if(!mesh)continue;
        const auto world=obj->GetComponent<TransformComponent>()->WorldNow();
        BoundingBox box;
        mesh->Bounds().Transform(box,world);
        float entry=0;
        if(!box.Intersects(start,ray,entry) || entry>nearest)continue;
        XMFLOAT3 hit;
        if(!mesh->SurfaceHit(world,start,ray,false,hit))continue;
        const float distance=XMVectorGetX(XMVector3Length(XMVectorSubtract(XMLoadFloat3(&hit),start)));
        if(distance<nearest){nearest=distance;point=hit;found=obj;}
    }
    if(!found)return false;
    return !vertex || found->GetComponent<ModelComponent>()->GetMesh()->SurfaceHit(
        found->GetComponent<TransformComponent>()->WorldNow(),start,ray,true,point);
}
}
