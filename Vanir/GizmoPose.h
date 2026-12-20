#pragma once
#include "GameObject.h"
#include "TransformComponent.h"
#include "InspectorUI.h"
#include <cmath>

// Re-evaluate each drag from the press pose. DirectXMath uses row vectors.
struct GizmoPose {
    DirectX::XMFLOAT3 position{},scale{};
    DirectX::XMFLOAT4 angles{};
    void Read(const TransformComponent& t){
        position=t.GetPosition();scale=t.GetScale();angles=t.GetLocalRotationRadians();
    }
    static DirectX::XMFLOAT3 Direction(const TransformComponent& t,int axis,bool local){
        using namespace DirectX;
        XMFLOAT3 dir{};
        (axis==0?dir.x:axis==1?dir.y:dir.z)=1.f;
        if(local)XMStoreFloat3(&dir,XMVector3Normalize(XMVector3TransformNormal(XMLoadFloat3(&dir),t.WorldNow())));
        return dir;
    }
    bool Move(InspectorUI& panel,GameObject& obj,const DirectX::XMFLOAT3& offset) const {
        using namespace DirectX;
        if(obj.locked || panel.GetHighlightedCameraGameobject()!=&obj)return false;
        auto delta=XMLoadFloat3(&offset);
        if(auto* parent=obj.Parent()){
            const auto basis=parent->GetComponent<TransformComponent>()->WorldNow();
            if(std::abs(XMVectorGetX(XMMatrixDeterminant(basis)))<1.e-8f)return false;
            delta=XMVector3TransformNormal(delta,XMMatrixInverse(nullptr,basis));
        }
        XMFLOAT3 target;
        XMStoreFloat3(&target,XMVectorAdd(XMLoadFloat3(&position),delta));
        panel.MoveGroup(target);
        return true;
    }
    bool Apply(GameObject& obj,bool rotate,int axis,bool local,float amount) const {
        using namespace DirectX;
        if(obj.locked || axis<0 || axis>(rotate?2:3) || !std::isfinite(amount))return false;
        auto* t=obj.GetComponent<TransformComponent>();
        if(!rotate && (local || axis==3)){
            auto value=scale;
            if(axis==0 || axis==3)value.x*=amount;
            if(axis==1 || axis==3)value.y*=amount;
            if(axis==2 || axis==3)value.z*=amount;
            t->Scale(value);
            return true;
        }
        auto basis=XMMatrixScalingFromVector(XMLoadFloat3(&scale));
        const auto rotation=XMMatrixRotationRollPitchYawFromVector(XMLoadFloat4(&angles));
        const auto change=rotate ?
            (axis==0?XMMatrixRotationX(amount):axis==1?XMMatrixRotationY(amount):XMMatrixRotationZ(amount)):
            XMMatrixScaling(axis==0?amount:1.f,axis==1?amount:1.f,axis==2?amount:1.f);
        if(local)basis=basis*change*rotation;
        else{
            basis=basis*rotation;
            if(auto* parent=obj.Parent()){
                auto world=parent->GetComponent<TransformComponent>()->WorldNow();
                world.r[3]=XMVectorSet(0,0,0,1);
                if(std::abs(XMVectorGetX(XMMatrixDeterminant(world)))<1.e-8f)return false;
                basis=basis*world*change*XMMatrixInverse(nullptr,world);
            }else basis=basis*change;
        }
        // Reject shear instead of silently losing it during scene serialization.
        return t->SetFromMatrix(basis*XMMatrixTranslationFromVector(XMLoadFloat3(&position)));
    }
};
