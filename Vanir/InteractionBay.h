#pragma once
#include "ComponentRegistry.h"
#include "Scene.h"
#include "StaticAsset.h"
#include "District.h"

struct CourseFinish
{
    float roughness=.54f, metal=.24f, weathering=0.f;
};

inline GameObject* PlaceCourseMesh(Scene& scene,const char* name,const District::Batch& mesh,
    DirectX::XMFLOAT3 position,float glow,CourseFinish finish={}){
    Assets::Part part;
    part.name=name;
    part.emission=glow;
    part.metal=finish.metal;
    part.roughness=finish.roughness;
    part.weathering=finish.weathering;
    part.indices=mesh.indices;
    for(const auto& v:mesh.vertices){
        Vertex_Input vertex{};
        vertex.Position={v.p.x,v.p.y,v.p.z};
        vertex.Color={v.color.x,v.color.y,v.color.z};
        vertex.Normal={v.n.x,v.n.y,v.n.z};
        vertex.UV={v.u,v.v};
        part.vertices.push_back(vertex);
    }
    auto* obj=Assets::Place(scene,part,position);
    if(!obj)throw std::runtime_error("Could not build the course mesh.");
    return obj;
}

inline GameObject* PlaceCourseBlock(Scene& scene,DirectX::XMFLOAT3 origin,const char* name,
    District::V p,District::V size,District::V color,float glow=0.f,CourseFinish finish={}){
    const District::V trim{.29f,.42f,.48f},dark{.02f,.04f,.06f};
    District::Batch mesh;
    mesh.box(0,0,0,size.x,size.y,size.z,color);
    if(size.y>2 && size.x>1){
        for(float sign:{-1.f,1.f})
            mesh.box(sign*(size.x*.5f-.06f),0,-size.z*.5f,.09f,size.y,.04f,trim);
        for(int i=-2;i<=2;++i)
            mesh.box(0,.52f*float(i),-size.z*.5f,size.x-.22f,.035f,.025f,dark);
    }
    auto* obj=PlaceCourseMesh(scene,name,mesh,{origin.x+p.x,origin.y+p.y,origin.z+p.z},glow,finish);
    auto& body=Components::physicsBody.Attach(*obj,true)->settings;
    body.halfX=size.x*.5f;
    body.halfY=size.y*.5f;
    body.halfZ=size.z*.5f;
    return obj;
}

// The editor and the packaged smoke test use the same generated, editable scene.
inline GameObject* AddInteractionBay(Scene& scene,DirectX::XMFLOAT3 origin){
    using V=District::V;
    using Action=Gameplay::Action;
    const V steel{.095f,.16f,.21f},trim{.29f,.42f,.48f},dark{.02f,.04f,.06f};
    const V orange{.98f,.30f,.045f},teal{.05f,.90f,.65f},gold{1.f,.68f,.08f};
    const auto initial=scene.GetObjects().size();
    auto place=[&](const char* name,V p,V size,V color,float glow=0.f){
        return PlaceCourseBlock(scene,origin,name,p,size,color,glow);
    };
    auto bind=[](GameObject* obj,Action kind){
        auto& spec=Components::interaction.Attach(*obj,true)->settings;
        spec.action=kind;
        spec.channel=kind==Action::Pickup?0:1;
    };
    try{
        place("Bay deck",{1.7f,-.2f,2},{7,.4f,10},trim);
        place("West panel",{-.65f,1.5f,2.7f},{2.3f,3,.4f},steel);
        place("East panel",{4.05f,1.5f,2.7f},{2.3f,3,.4f},steel);
        place("Lintel",{1.7f,3.2f,2.7f},{7,.4f,.55f},dark);
        bind(place("Lift gate",{1.7f,1.48f,2.7f},{2.36f,2.96f,.32f},orange),Action::Door);
        bind(place("Gate button",{0,1.6f,2.4f},{.48f,.48f,.18f},teal,1.2f),Action::Button);
        bind(place("Gate switch",{3.4f,1.6f,2.4f},{.28f,.64f,.18f},gold,1.1f),Action::Switch);
        place("Supply stand",{1.7f,.63f,4.7f},{.8f,1.26f,.8f},steel);
        bind(place("Power cell",{1.7f,1.56f,4.7f},{.36f,.60f,.36f},teal,1.4f),Action::Pickup);
        auto player=std::make_unique<GameObject>("Bay player");
        player->GetComponent<TransformComponent>()->SetLocalPosition({origin.x,origin.y+1.f,origin.z});
        Components::controller.Attach(*player,false);
        scene.AddGameObject(player.get());
        return player.release();
    }catch(...){
        while(scene.GetObjects().size()>initial)scene.RemoveGameObject(scene.GetObjects().back());
        throw;
    }
}
