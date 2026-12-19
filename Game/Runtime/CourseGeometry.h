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
