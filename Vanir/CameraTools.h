#pragma once
#include "Scene.h"
namespace CameraTools {
    // The side render target is shared by the docked preview and Game view.
    inline bool rendered=false;
    inline bool gameFrame=false;
    inline GameObject* Active(const Scene& scene){
        for(auto* obj:scene.GetObjects()){
            const auto* lens=obj->GetComponent<CameraComponent>();
            if(lens && lens->activeInGame && !obj->GetToBeRemoved())return obj;
        }
        return nullptr;
    }
    inline void Activate(Scene& scene,GameObject* selected){
        for(auto* obj:scene.GetObjects())
            if(auto* lens=obj->GetComponent<CameraComponent>())lens->activeInGame=obj==selected;
    }
    bool Align(GameObject& target,GameObject& eye);
    bool Draw(Scene& scene,InspectorUI& panel,ImVec2 origin,ImVec2 size,bool click);
}
