#include "VanaheimPCH.h"
#include "StaticAsset.h"
#include "AssetIndex.h"
#include "AssetPack.h"
#include "Scene.h"
#include "Mesh.h"
#include "Graphics.h"
#include "Material_Basic.h"
#include <algorithm>
#include <cmath>
#include <memory>
#include <stdexcept>
#include <yaml-cpp/yaml.h>

#pragma warning(push,0)
#define CGLTF_IMPLEMENTATION
#include "../Libs/cgltf/cgltf.h"
#pragma warning(pop)
#undef CGLTF_IMPLEMENTATION
#include "GltfSkin.h"

namespace Assets
{
using namespace DirectX;
static void Require(bool ok,const char* message)
{
    if (!ok) throw std::runtime_error(message);
}

static fs::path Checked(fs::path path)
{
    auto root=fs::canonical("../Game/Assets");
    auto relative=fs::canonical(path).lexically_relative(root);
    Require(!relative.empty() && *relative.begin()!=".." && fs::is_regular_file(path),"Asset outside Game/Assets");
    Require(fs::file_size(path)<=32*1024*1024,"Asset exceeds 32 MiB");
    return fs::path("../Game/Assets")/relative;
}

static void Finish(Part& p,bool generate)
{
    Require(!p.vertices.empty() && !p.indices.empty() && p.indices.size()%3==0,"Expected triangles");
    if (generate)
    {
        for (auto& v:p.vertices) v.Normal={0,0,0};
        for (size_t i=0;i<p.indices.size();i+=3)
        {
            auto& a=p.vertices.at(p.indices[i]);
            auto& b=p.vertices.at(p.indices[i+1]);
            auto& c=p.vertices.at(p.indices[i+2]);
            auto n=XMVector3Cross(XMLoadFloat3(&b.Position)-XMLoadFloat3(&a.Position),
                                  XMLoadFloat3(&c.Position)-XMLoadFloat3(&a.Position));
            for (auto* v:{&a,&b,&c}) XMStoreFloat3(&v->Normal,XMLoadFloat3(&v->Normal)+n);
        }
    }
    for (auto& v:p.vertices)
    {
        auto n=XMLoadFloat3(&v.Normal);
        if (XMVectorGetX(XMVector3LengthSq(n))<1e-12f) n=XMVectorSet(0,1,0,0);
        XMStoreFloat3(&v.Normal,XMVector3Normalize(n));
        float values[22];
        std::memcpy(values,&v,sizeof(values));
        for (float f:values) Require(std::isfinite(f) && std::abs(f)<1e7f,"Invalid vertex");
    }
}

static Part Obj(const fs::path& path)
{
    Part p;
    std::ifstream file(path);
    std::vector<XMFLOAT3> points,normals;
    std::vector<XMFLOAT2> uvs;
    std::string line;
    bool missing=false;
    auto index=[](const std::string& field,size_t count)
    {
        const auto i=std::stoll(field);
        Require(i!=0 && i>=-static_cast<long long>(count) && i<=static_cast<long long>(count),"Invalid OBJ index");
        return i>0 ? size_t(i-1) : size_t(static_cast<long long>(count)+i);
    };
    while(std::getline(file,line))
    {
        std::istringstream row(line);
        std::string key;
        row>>key;
        if (key=="v" || key=="vn")
        {
            XMFLOAT3 v{};
            Require(bool(row>>v.x>>v.y>>v.z),"Invalid OBJ coordinates");
            (key=="v"?points:normals).push_back(v);
        }
        else if (key=="vt")
        {
            XMFLOAT2 uv{};
            Require(bool(row>>uv.x>>uv.y),"Invalid UV");
            uvs.push_back({uv.x,1-uv.y});
        }
        else if (key=="f")
        {
            uint32_t first=static_cast<uint32_t>(p.vertices.size());
            std::string item;
            while(row>>item && item[0]!='#')
            {
                Require(p.vertices.size()<500000,"Too many OBJ corners");
                std::istringstream fields(item);
                std::string a,b,c;
                std::getline(fields,a,'/'); std::getline(fields,b,'/'); std::getline(fields,c,'/');
                Vertex_Input v{};
                v.Color={.65f,.65f,.65f};
                v.Position=points.at(index(a,points.size()));
                v.Position.z=-v.Position.z;
                if (!b.empty()) v.UV=uvs.at(index(b,uvs.size()));
                if (!c.empty())
                {
                    v.Normal=normals.at(index(c,normals.size()));
                    v.Normal.z=-v.Normal.z;
                }
                else missing=true;
                auto last=static_cast<uint32_t>(p.vertices.size());
                p.vertices.push_back(v);
                if(last>=first+2) p.indices.insert(p.indices.end(),{first,last,last-1});
            }
            Require(p.vertices.size()>=first+3,"Incomplete face");
        }
    }
    Finish(p,missing);
    return p;
}

static void Gltf(const fs::path& path,Package& result)
{
    cgltf_options opt{};
    cgltf_data* raw=nullptr;
    auto filename=path.string();
    if(AssetPack::mounted){
        const auto& data=AssetPack::mounted->Require(path.generic_string());
        Require(cgltf_parse(&opt,data.data(),data.size(),&raw)==cgltf_result_success,"Malformed packed glTF");
    }else Require(cgltf_parse_file(&opt,filename.c_str(),&raw)==cgltf_result_success,"Malformed glTF");
    std::unique_ptr<cgltf_data,decltype(&cgltf_free)> data(raw,cgltf_free);
    if(AssetPack::mounted)Require(!raw->images_count,"Packed glTF must be self-contained");
    Require(raw->nodes_count<=4096 && raw->buffers_count<=64,"Excessive glTF structure");
    size_t bytes=0;
    for(size_t i=0;i<raw->buffers_count;++i)
    {
        auto& b=raw->buffers[i];
        Require(b.size<=64*1024*1024-bytes,"Buffer limit");
        bytes+=b.size;
        if(b.uri && std::strncmp(b.uri,"data:",5)!=0)
        {
            Require(!AssetPack::mounted,"External buffer in packed glTF");
            Require(!std::strchr(b.uri,'%') && !std::strchr(b.uri,':'),"Use local buffer names");
            auto dep=Checked(path.parent_path()/b.uri);
            Require(fs::file_size(dep)>=b.size,"Short buffer");
            result.dependencies.push_back(dep);
        }
    }
    Require(cgltf_load_buffers(&opt,raw,filename.c_str())==cgltf_result_success,"Missing buffer");
    Require(cgltf_validate(raw)==cgltf_result_success,"Invalid glTF layout");
    auto texture=[&](const cgltf_texture_view& view)->std::string
    {
        if(!view.texture) return {};
        auto* img=view.texture->image;
        Require(img && img->uri && view.texcoord==0 && !view.has_transform,"Use external textures with UV0");
        auto dep=Checked(path.parent_path()/img->uri);
        result.dependencies.push_back(dep);
        return dep.generic_string();
    };
    size_t total=0,indices=0;
    for(size_t j=0;j<raw->nodes_count;++j)
    {
        auto* node=&raw->nodes[j];
        if(!node->mesh) continue;
        auto* root=node;
        size_t depth=0;
        while(root->parent) { Require(++depth<256,"Deep node hierarchy"); root=root->parent; }
        auto* scene=raw->scene?raw->scene:(raw->scenes_count?raw->scenes:nullptr);
        if(scene && (!scene->nodes_count || std::find(scene->nodes,scene->nodes+scene->nodes_count,root)==scene->nodes+scene->nodes_count)) continue;
        // A skin supplies world transforms through joints and inverse binds.
        float matrix[16];
        cgltf_node_transform_world(node,matrix);
        XMFLOAT4X4 world(matrix);
        auto transform=(node->skin?XMMatrixIdentity():XMLoadFloat4x4(&world))*XMMatrixScaling(1,1,-1);
        float det=XMVectorGetX(XMMatrixDeterminant(transform));
        Require(std::abs(det)>1e-12f,"Singular node");
        auto normalMatrix=XMMatrixTranspose(XMMatrixInverse(nullptr,transform));
        for(size_t k=0;k<node->mesh->primitives_count;++k)
        {
            const auto& prim=node->mesh->primitives[k];
            Require(prim.type==cgltf_primitive_type_triangles && !prim.has_draco_mesh_compression && result.parts.size()<64,"Expected triangles");
            auto* pos=cgltf_find_accessor(&prim,cgltf_attribute_type_position,0);
            auto* norm=cgltf_find_accessor(&prim,cgltf_attribute_type_normal,0);
            auto* uv=cgltf_find_accessor(&prim,cgltf_attribute_type_texcoord,0);
            auto* col=cgltf_find_accessor(&prim,cgltf_attribute_type_color,0);
            Require(pos && pos->count<=500000-total,"Missing positions or excessive mesh");
            total+=pos->count;
            auto& p=result.parts.emplace_back();
            if(node->skin)p.rig=Skeletal::DecodeSkin(*raw,*node->skin,prim,pos->count);
            XMFLOAT3 tint{1,1,1};
            if(auto* mat=prim.material)
            {
                const auto& m=mat->pbr_metallic_roughness;
                tint={m.base_color_factor[0],m.base_color_factor[1],m.base_color_factor[2]};
                p.metal=m.metallic_factor; p.roughness=m.roughness_factor;
                if(mat->alpha_mode==cgltf_alpha_mode_blend) p.opacity=m.base_color_factor[3];
                p.base=texture(m.base_color_texture);
                p.mr=texture(m.metallic_roughness_texture);
                p.normal=texture(mat->normal_texture);
            }
            for(size_t i=0;i<pos->count;++i)
            {
                Vertex_Input v{};
                float f[4]{};
                Require(cgltf_accessor_read_float(pos,i,f,4)!=0,"Invalid positions");
                XMStoreFloat3(&v.Position,XMVector3TransformCoord(XMVectorSet(f[0],f[1],f[2],1),transform));
                if(norm)
                {
                    Require(cgltf_accessor_read_float(norm,i,f,4)!=0,"Invalid normal");
                    XMStoreFloat3(&v.Normal,XMVector3TransformNormal(XMVectorSet(f[0],f[1],f[2],0),normalMatrix));
                }
                if(uv) { Require(cgltf_accessor_read_float(uv,i,f,4)!=0,"Invalid UV"); v.UV={f[0],f[1]}; }
                v.Color=tint;
                if(col)
                {
                    Require(cgltf_accessor_read_float(col,i,f,4)!=0,"Invalid vertex color");
                    v.Color={f[0]*tint.x,f[1]*tint.y,f[2]*tint.z};
                }
                p.vertices.push_back(v);
            }
            size_t count=prim.indices?prim.indices->count:pos->count;
            Require(count<=3000000-indices && count%3==0,"Invalid triangle count");
            indices+=count;
            for(size_t i=0;i<count;++i)
            {
                auto idx=prim.indices?cgltf_accessor_read_index(prim.indices,i):i;
                Require(idx<pos->count,"Index outside mesh");
                p.indices.push_back(static_cast<uint32_t>(idx));
                if(det<0 && i%3==2) std::swap(p.indices[i],p.indices[i-1]);
            }
            Finish(p,!norm);
        }
    }
}

Package Decode(const fs::path& input)
{
    Package result;
    if(AssetPack::mounted)Require(input.extension()==".gltf","Packed meshes require a self-contained glTF");
    auto path=AssetPack::mounted?input:Checked(input);
    result.dependencies.push_back(path);
    YAML::Node prefab;
    if(path.extension()==".prefab")
    {
        Require(fs::file_size(path)<65536,"Prefab too large");
        prefab=YAML::LoadFile(path.string());
        AssetLinks::Index index;
        index.Load();
        const auto fallback=(path.parent_path()/prefab["source"].as<std::string>()).generic_string();
        const auto source=index.Lookup(prefab["sourceId"].as<std::string>(""),fallback);
        path=Checked(AssetLinks::Resolve(source));
        result.dependencies.push_back(path);
    }
    if(path.extension()==".obj") result.parts.push_back(Obj(path));
    else if(path.extension()==".gltf" || path.extension()==".glb") Gltf(path,result);
    else throw std::runtime_error("Expected .obj, .gltf, .glb or .prefab");
    Require(!result.parts.empty(),"No meshes in scene");
    size_t i=0;
    for(auto& part:result.parts)
    {
        part.name=input.stem().string()+" "+std::to_string(++i);
        if(prefab.IsMap())
        {
            auto value=[&](const char* key,float fallback,float high)
            {
                float f=prefab[key].as<float>(fallback);
                Require(f>=0 && f<=high,"Invalid prefab property");
                return f;
            };
            part.roughness=value("roughness",part.roughness,1);
            part.metal=value("metallic",part.metal,1);
            part.weathering=value("weathering",0,1);
            part.emission=value("emission",0,100);
            part.opacity=value("opacity",part.opacity,1);
            float scale=value("scale",1,1000);
            Require(scale>.0001f,"Invalid scale");
            Require(!part.rig || scale==1.f,"Scale a skinned model using its object transform");
            for(auto& vertex:part.vertices)
            {
                auto& xyz=vertex.Position;
                xyz.x*=scale; xyz.y*=scale; xyz.z*=scale;
            }
        }
    }
    return result;
}

static bool Bind(Material_Basic& surface,const Part& p)
{
    if (!surface.GetEffect() || FAILED(surface.LoadPBRTextures(p.base,p.mr,p.normal))) return false;
    if (FAILED(surface.SetLandscape(p.scatter,p.coarseIndices,p.water,p.grid))) return false;
    surface.SetEmission(p.emission);
    surface.SetWeathering(p.weathering);
    return SUCCEEDED(surface.SetSurfaceProperties(p.roughness,p.metal)) && SUCCEEDED(surface.SetOpacity(p.opacity));
}

GameObject* Place(Scene& scene,const Part& p,XMFLOAT3 position)
{
    if (p.vertices.empty() || p.indices.empty()) return nullptr;
    auto mesh=std::make_unique<Mesh>();
    if(p.rig)mesh->AttachSkin(p.rig,p.vertices);
    mesh->Initialize(p.vertices,p.indices);
    if(p.grid) mesh->terrainGrid=p.vertices;
    if(!mesh->GetVBuffer() || !mesh->GetIBuffer()) return nullptr;
    auto object=std::make_unique<GameObject>(p.name);
    object->SetParentScene(&scene);
    object->GetComponent<TransformComponent>()->Translate(position);
    auto* model=new ModelComponent(mesh.get());
    object->AddComponent(model);
    auto* surface=new Material_Basic();
    surface->SetName(p.name);
    model->AddMaterial(surface);
    if(!Bind(*surface,p)) return nullptr;
    object->Initialize();
    object->PostInitialize();
    if(!mesh->GetInputLayout()) return nullptr;
    Locator::GetResourceManagerService()->Store3DMesh(mesh.get(),p.name);
    mesh.release();
    scene.AddGameObject(object.get());
    return object.release();
}

bool Replace(GameObject& object,const Part& p)
{
    auto* model=object.GetComponent<ModelComponent>();
    auto* surface=model?dynamic_cast<Material_Basic*>(model->GetMaterial()):nullptr;
    if(!surface || !model->GetMesh() || p.vertices.empty() || p.indices.empty()) return false;
    Mesh staged;
    if(p.rig)staged.AttachSkin(p.rig,p.vertices);
    staged.Initialize(p.vertices,p.indices);
    if(p.grid) staged.terrainGrid=p.vertices;
    if(!staged.GetVBuffer() || !staged.GetIBuffer()) return false;
    if(!(p.grid && !model->GetMesh()->terrainGrid.empty()) && !Bind(*surface,p)) return false;
    model->GetMesh()->SwapGeometry(staged);
    return true;
}
}
