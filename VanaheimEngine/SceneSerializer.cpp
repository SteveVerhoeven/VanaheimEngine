#include "VanaheimPCH.h"
#include "SceneSerializer.h"
#include "AssetLinks.h"
#include <unordered_map>

#include "yaml-cpp/yaml.h"
#include <fstream>

#include "Scene.h"
#include "LightComponent.h"
#include "ComponentRegistry.h"
#include <unordered_set>
#include "Mesh.h"
#include "Graphics.h"

#include "Material_Basic.h"
#include "Material_GPUInstance.h"
#include "Material_ProcGen.h"
#include "Material_ProcGen_GPU.h"

#include "OBJWriter.h"
#include "OBJParser.h"
#include "Texture.h"

#include "Subject.h"
#include <memory>
#include <cmath>
#include <type_traits>

namespace YAML
{
	template<>
	struct convert<DirectX::XMFLOAT2>
	{
		static Node encode(const DirectX::XMFLOAT2& rhs)
		{
			Node node{};
			node.push_back(rhs.x);
			node.push_back(rhs.y);
            return node;
		}
		static bool decode(const Node& pNode, DirectX::XMFLOAT2& rhs)
		{
			if (!pNode.IsSequence() || pNode.size() != 2)
				return false;

			rhs.x = pNode[0].as<float>();
			rhs.y = pNode[1].as<float>();

			return true;
		}
	};
	template<>
	struct convert<DirectX::XMINT2>
	{
		static Node encode(const DirectX::XMINT2& rhs)
		{
			Node node{};
			node.push_back(rhs.x);
			node.push_back(rhs.y);
            return node;
		}
		static bool decode(const Node& pNode, DirectX::XMINT2& rhs)
		{
			if (!pNode.IsSequence() || pNode.size() != 2)
				return false;

			rhs.x = pNode[0].as<int>();
			rhs.y = pNode[1].as<int>();

			return true;
		}
	};
	template<>
	struct convert<DirectX::XMFLOAT3>
	{
		static Node encode(const DirectX::XMFLOAT3& rhs)
		{
			Node node{};
			node.push_back(rhs.x);
			node.push_back(rhs.y);
			node.push_back(rhs.z);
            return node;
		}
		static bool decode(const Node& pNode, DirectX::XMFLOAT3& rhs)
		{
			if (!pNode.IsSequence() || pNode.size() != 3)
				return false;

			rhs.x = pNode[0].as<float>();
			rhs.y = pNode[1].as<float>();
			rhs.z = pNode[2].as<float>();

			return true;
		}
	};
	template<>
	struct convert<DirectX::XMFLOAT4>
	{
		static Node encode(const DirectX::XMFLOAT4& rhs)
		{
			Node node{};
			node.push_back(rhs.x);
			node.push_back(rhs.y);
			node.push_back(rhs.z);
			node.push_back(rhs.w);
            return node;
		}
		static bool decode(const Node& pNode, DirectX::XMFLOAT4& rhs)
		{
			if (!pNode.IsSequence() || pNode.size() != 4)
				return false;

			rhs.x = pNode[0].as<float>();
			rhs.y = pNode[1].as<float>();
			rhs.z = pNode[2].as<float>();
			rhs.w = pNode[3].as<float>();

			return true;
		}
	};
	template<>
	struct convert<DirectX::XMFLOAT4X4>
	{
		static Node encode(const DirectX::XMFLOAT4X4& rhs)
		{
			Node node{};
			for (const auto& row : rhs.m)
                for (float value : row) node.push_back(value);
            return node;
		}
		static bool decode(const Node& pNode, DirectX::XMFLOAT4X4& rhs)
		{
			if (!pNode.IsSequence() || pNode.size() != 16)
				return false;

			size_t i = 0;
            for (auto& row : rhs.m)
                for (float& value : row) value = pNode[i++].as<float>();
            return true;
		}
	};
	template<>
	struct convert<std::vector<Texture*>>
	{
		static Node encode(const std::vector<Texture*>& pRhs)
		{
			Node node{};

			const size_t textureCount{ pRhs.size() };
			for (size_t i{}; i < textureCount; ++i)
			{
				node.push_back(pRhs[i]->GetFilePath());
			}
            return node;
		}
		static bool decode(const Node& pNode, std::vector<Texture*>& pRhs)
		{
			if (!pNode.IsSequence() || pNode.size() != 2)
				return false;
			
			ResourceManager* pResourceManager{ Locator::GetResourceManagerService() };
			const size_t nodeSize{ pNode.size() };
			for (size_t i{}; i < nodeSize; ++i)
			{
				pRhs.push_back(pResourceManager->LoadTexture(pNode[i].as<std::string>(), false));
			}

			return true;
		}
	};
}

YAML::Emitter& operator<<(YAML::Emitter& out, const DirectX::XMFLOAT2& f)
{
	out << YAML::Flow;
	out << YAML::BeginSeq << f.x << f.y << YAML::EndSeq;

	return out;
}
YAML::Emitter& operator<<(YAML::Emitter& out, const DirectX::XMINT2& f)
{
	out << YAML::Flow;
	out << YAML::BeginSeq << f.x << f.y << YAML::EndSeq;

	return out;
}
YAML::Emitter& operator<<(YAML::Emitter& out, const DirectX::XMFLOAT3& f)
{
	out << YAML::Flow;
	out << YAML::BeginSeq << f.x << f.y << f.z << YAML::EndSeq;

	return out;
}
YAML::Emitter& operator<<(YAML::Emitter& out, const DirectX::XMFLOAT4& f)
{
	out << YAML::Flow;
	out << YAML::BeginSeq << f.x << f.y << f.z << f.w << YAML::EndSeq;

	return out;
}
YAML::Emitter& operator<<(YAML::Emitter& out, const DirectX::XMFLOAT4X4& f)
{
	out << YAML::Flow;
	out << YAML::BeginSeq << f._11 
						  << f._12 
						  << f._13 
						  << f._14
						  
						  << f._21 
						  << f._22 
						  << f._23 
						  << f._24
						    
						  << f._31 
						  << f._32 
						  << f._33 
						  << f._34						  
						    
						  << f._41 
						  << f._42 
						  << f._43 
						  << f._44 
						  << YAML::EndSeq;

	return out;
}

namespace
{
    template<class T>
    YAML::Binary Payload(const std::vector<T>& data)
    {
        static_assert(std::is_trivially_copyable<T>::value, "Mesh data must be plain");
        if (data.empty()) throw std::runtime_error("Empty geometry");
        return YAML::Binary(reinterpret_cast<const unsigned char*>(data.data()), data.size()*sizeof(T));
    }
    template<class T>
    std::vector<T> Decode(const YAML::Node& node, size_t limit)
    {
        const auto data = node.as<YAML::Binary>();
        if (!data.size() || data.size()%sizeof(T) || data.size()/sizeof(T) > limit)
            throw std::runtime_error("Invalid geometry length");
        std::vector<T> result(data.size()/sizeof(T));
        std::memcpy(result.data(),data.data(),data.size());
        return result;
    }
    // Keep bind vertices, hierarchy and keyframes in the snapshot. No source
    // file access is needed to duplicate a rig, enter Play or reopen a scene.
    static_assert(sizeof(Skeletal::Bone)==100 && sizeof(Skeletal::Weights)==24 &&
                  sizeof(Skeletal::Key)==20,"Update the LE skin payload version");
    YAML::Node EncodeSkin(const Mesh_Base::SkinState& state)
    {
        YAML::Node out;
        out["version"]=1;
        out["bones"]=Payload(state.rig->bones);
        out["weights"]=Payload(state.rig->influences);
        out["clip"]=state.playback.clip;
        out["speed"]=state.playback.speed;
        out["start"]=state.playback.start;
        out["loop"]=state.playback.loop;
        out["response"]=state.playback.response;
        out["radius"]=state.playback.radius;
        out["fade"]=state.playback.fade;
        out["marker"]=state.playback.marker;
        out["clips"]=YAML::Node(YAML::NodeType::Sequence);
        for(const auto& clip:state.rig->clips){
            YAML::Node item;
            item["name"]=clip.name;
            for(const auto& track:clip.tracks){
                YAML::Node channel;
                channel["bone"]=track.bone;
                channel["path"]=track.path;
                channel["step"]=track.step;
                channel["keys"]=Payload(track.keys);
                item["tracks"].push_back(channel);
            }
            out["clips"].push_back(item);
        }
        return out;
    }
    void RestoreSkin(const YAML::Node& node,Mesh& mesh,const std::vector<Vertex_Input>& vertices)
    {
        using namespace Skeletal;
        Check(node["version"].as<int>()==1,"Unknown skin layout");
        auto rig=std::make_shared<Rig>();
        rig->bones=Decode<Bone>(node["bones"],128);
        rig->influences=Decode<Weights>(node["weights"],100000);
        const auto clips=node["clips"];
        Check(clips.IsSequence() && clips.size()<=32,"Clip limit");
        size_t remaining=100000;
        for(size_t i=0;i<clips.size();++i){
            auto& clip=rig->clips.emplace_back();
            clip.name=clips[i]["name"].as<std::string>();
            const auto tracks=clips[i]["tracks"];
            Check(tracks.IsSequence() && tracks.size()<=384,"Track limit");
            for(size_t j=0;j<tracks.size();++j){
                const auto channel=tracks[j];
                auto& track=clip.tracks.emplace_back();
                track.bone=channel["bone"].as<int>();
                track.path=channel["path"].as<int>();
                track.step=channel["step"].as<bool>();
                track.keys=Decode<Key>(channel["keys"],remaining);
                remaining-=track.keys.size();
            }
        }
        Validate(*rig,vertices.size());
        mesh.AttachSkin(rig,vertices,{node["clip"].as<int>(),node["speed"].as<float>(),
            node["start"].as<float>(),node["loop"].as<bool>(),
            node["response"]?node["response"].as<int>():-1,
            node["radius"]?node["radius"].as<float>():6.f,
            node["fade"]?node["fade"].as<float>():.35f,
            node["marker"]?node["marker"].as<float>():.25f});
    }
    // A loader needs the same services as a normal scene. Restore on every exit.
    struct SceneLoadScope
    {
        ResourceManager* original = Locator::GetResourceManagerService();
        ResourceManager staged;
        SceneLoadScope() { Locator::ProvideResourceService(&staged); }
        ~SceneLoadScope() { Locator::ProvideResourceService(original); }
    };

    YAML::Node EncodeLighting(const LightingSettings& l)
    {
        YAML::Node node;
        auto triple = [](const float* v) { return std::vector<float>{v[0],v[1],v[2]}; };
        node["direction"] = triple(l.direction);
        node["color"] = triple(l.color);
        node["ambient"] = triple(l.ambient);
        node["fogColor"] = triple(l.fogColor);
        node["skyZenith"] = triple(l.skyZenith);
        node["shadowCenter"] = triple(l.shadowCenter);
        node["intensity"] = l.intensity;
        node["exposure"] = l.exposure;
        node["environment"] = l.environment;
        node["occlusion"] = l.occlusion;
        node["bloom"] = l.bloom;
        node["saturation"] = l.saturation;
        node["contrast"] = l.contrast;
        node["clouds"] = l.clouds;
        node["antiAlias"] = l.antiAlias;
        node["fogDensity"] = l.fogDensity;
        node["shadowRadius"] = l.shadowRadius;
        node["skyFill"] = l.skyFill;
        node["shadowBias"] = l.shadowBias;
        node["shadowSoftness"] = l.shadowSoftness;
        for (const auto& lamp : l.lights)
        {
            YAML::Node entry;
            entry["position"]=triple(lamp.position);
            entry["color"]=triple(lamp.color);
            entry["direction"]=triple(lamp.direction);
            entry["radius"]=lamp.radius;
            entry["intensity"]=lamp.intensity;
            entry["coneCosine"]=lamp.coneCosine;
            node["lights"].push_back(entry);
        }
        return node;
    }
    float ReadScalar(const YAML::Node& node)
    {
        const float value=node.as<float>();
        if (!std::isfinite(value)) throw std::runtime_error("Non-finite scalar");
        return value;
    }
    float Bounded(const YAML::Node& node, float low, float high)
    {
        float value=ReadScalar(node);
        if (value<low || value>high) throw std::runtime_error("Out of range");
        return value;
    }
    void Triple(const YAML::Node& node, float* target)
    {
        if (!node.IsSequence() || node.size()!=3) throw std::runtime_error("Expected three floats");
        for (size_t i=0;i<3;++i) target[i]=ReadScalar(node[i]);
    }
    LightingSettings DecodeLighting(const YAML::Node& node)
    {
        LightingSettings l{};
        Triple(node["direction"],l.direction);
        Triple(node["color"],l.color);
        Triple(node["ambient"],l.ambient);
        Triple(node["fogColor"],l.fogColor);
        Triple(node["skyZenith"],l.skyZenith);
        Triple(node["shadowCenter"],l.shadowCenter);
        l.intensity = Bounded(node["intensity"],0.0f,100000.0f);
        if (node["environment"]) l.environment = Bounded(node["environment"],0,4);
        l.exposure = Bounded(node["exposure"],0.0f,100.0f);
        l.occlusion = Bounded(node["occlusion"],0.0f,2.0f);
        l.bloom = Bounded(node["bloom"],0.0f,1.0f);
        l.saturation = Bounded(node["saturation"],0.0f,2.0f);
        l.contrast = Bounded(node["contrast"],0.0f,2.0f);
        l.clouds = Bounded(node["clouds"],0.0f,1.0f);
        l.antiAlias = Bounded(node["antiAlias"],0.0f,1.0f);
        l.fogDensity = Bounded(node["fogDensity"],0.0f,1.0f);
        l.shadowRadius = Bounded(node["shadowRadius"],0.001f,1000000.0f);
        if (node["skyFill"]) l.skyFill = Bounded(node["skyFill"],0.f,2.f);
        if (node["shadowBias"]) l.shadowBias = Bounded(node["shadowBias"],0.f,.005f);
        if (node["shadowSoftness"]) l.shadowSoftness = Bounded(node["shadowSoftness"],0.f,2.f);
        if (l.direction[0]*l.direction[0]+l.direction[1]*l.direction[1]+l.direction[2]*l.direction[2]<1e-8f)
            throw std::runtime_error("Invalid sun direction");
        const auto lights = node["lights"];
        if (!lights.IsSequence() || lights.size()>LightingSettings::Capacity) throw std::runtime_error("Invalid lights");
        for (size_t i=0;i<lights.size();++i)
        {
            auto& lamp=l.lights[i];
            const auto entry=lights[i];
            Triple(entry["position"],lamp.position);
            Triple(entry["color"],lamp.color);
            Triple(entry["direction"],lamp.direction);
            lamp.radius=Bounded(entry["radius"],0,100000);
            lamp.intensity=Bounded(entry["intensity"],0,100000);
            lamp.coneCosine=Bounded(entry["coneCosine"],-1,.9999f);
        }
        return l;
    }
}

bool SceneSerializer::Write(YAML::Emitter& out,const Scene* pScene)
{
    assets.Load();
    out.SetFloatPrecision(9);
    out << YAML::BeginMap << YAML::Key << "Scene" << YAML::Value << pScene->m_Name;
    out << YAML::Key << "Format" << YAML::Value << 3;
    out << YAML::Key << "Lighting" << YAML::Value << EncodeLighting(pScene->GetLighting());
    out << YAML::Key << "Shadows" << YAML::Value << pScene->AreShadowsEnabled();
    out << YAML::Key << "GameObjects" << YAML::Value << YAML::BeginSeq;
    for (auto* object : pScene->GetObjects())
    {
        if (!object) return false;
        SerializeGameObject(out, object);
    }
    out << YAML::EndSeq << YAML::EndMap;
    return out.good() && out.size()<=128u*1024u*1024u;
}

std::string SceneSerializer::Snapshot(const Scene& source)
{
    YAML::Emitter out;
    if(!Write(out,&source))throw std::runtime_error("Scene snapshot failed or exceeds 128 MiB.");
    return std::string(out.c_str(),out.size());
}

bool SceneSerializer::Serialize(const std::string& filePath, const Scene* pScene,void (*beforePublish)())
try
{
    YAML::Emitter out;
    if (!pScene || filePath.empty() || !Write(out,pScene)) return false;
    const auto temp=filePath+".tmp-"+std::to_string(GetCurrentProcessId())+"-"+std::to_string(GetTickCount64());
    HANDLE handle=CreateFileA(temp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    if (handle==INVALID_HANDLE_VALUE) return false;
    DWORD written=0;
    const DWORD size=static_cast<DWORD>(out.size());
    const bool complete=WriteFile(handle,out.c_str(),size,&written,nullptr) && written==size && FlushFileBuffers(handle);
    CloseHandle(handle);
    if(complete && beforePublish)beforePublish();
    if (complete && MoveFileExA(temp.c_str(),filePath.c_str(),MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) return true;
    DeleteFileA(temp.c_str());
    return false;
}
catch (const std::exception&) { return false; }

std::string SceneSerializer::ResolvePath(const std::string& path,bool texture)
{
    if(path.empty())return path;
    auto it=replacements.find(path);
    if(it!=replacements.end())return it->second;
    if(path.find('\0')!=std::string::npos)throw std::runtime_error("Invalid asset path");
    if(GetFileAttributesA(path.c_str())!=INVALID_FILE_ATTRIBUTES)return path;
    auto redirect=AssetLinks::Resolve(path);
    if(redirect!=path){replacements.emplace(path,redirect);return redirect;}
    if(resolveMissing){
        auto result=resolveMissing(path,texture);
        if(!result.empty() && GetFileAttributesA(result.c_str())!=INVALID_FILE_ATTRIBUTES){
            replacements.emplace(path,result);return result;
        }
    }
    throw std::runtime_error("Missing asset: "+path);
}

// Optional versioned records extend format 3 without rewriting old native components.
static void WriteRegistered(YAML::Emitter& out,const GameObject& obj)
{
    bool opened=false;
    Components::Visit([&](const auto& schema){
        auto* part=schema.Find(obj);
        if(!part)return;
        if(!opened){
            out<<YAML::Key<<"Components"<<YAML::Value<<YAML::BeginMap;
            opened=true;
        }
        out<<YAML::Key<<schema.key<<YAML::Value<<YAML::BeginMap
           <<YAML::Key<<"version"<<YAML::Value<<schema.version;
        for(const auto& prop:schema.fields){
            const float n=prop.get(*part);
            if(!prop.Valid(n))throw std::runtime_error(std::string("Invalid component property: ")+prop.key);
            out<<YAML::Key<<prop.key<<YAML::Value;
            if(prop.toggle)out<<(n!=0.f);else out<<n;
        }
        out<<YAML::EndMap;
    });
    if(opened)out<<YAML::EndMap;
}

static void ReadRegistered(const YAML::Node& node,GameObject& obj)
{
    const auto records=node["Components"];
    if(!records)return;
    if(!records.IsMap())throw std::runtime_error("Expected component map");
    for(const auto& record:records){
        const auto key=record.first.as<std::string>();
        const YAML::Node data=record.second;
        bool found=false;
        Components::Visit([&](const auto& schema){
            if(key!=schema.key)return;
            if(found || schema.Find(obj) || !data.IsMap() || data["version"].as<int>()!=schema.version)
                throw std::runtime_error("Duplicate or incompatible component: "+key);
            found=true;
            auto* part=schema.Attach(obj,false);
            if(!part)throw std::runtime_error("Missing component dependency: "+key);
            std::unordered_set<std::string> seen;
            for(const auto& entry:data){
                const auto name=entry.first.as<std::string>();
                if(!seen.insert(name).second)throw std::runtime_error("Duplicate property: "+name);
                if(name=="version")continue;
                bool accepted=false;
                for(const auto& prop:schema.fields)if(name==prop.key){
                    const float n=prop.toggle?float(entry.second.as<bool>()):entry.second.as<float>();
                    accepted=prop.Apply(*part,n);
                    break;
                }
                if(!accepted)throw std::runtime_error("Unknown or invalid property: "+key+"."+name);
            }
        });
        if(!found)throw std::runtime_error("Unsupported component: "+key);
    }
}

static void ReadPrefabLink(const YAML::Node& node,GameObject& object)
{
    const auto link=node["Prefab"];
    if(!link)return;
    if(!link.IsMap())throw std::runtime_error("Invalid prefab link");
    auto& p=object.prefab;
    p.key=link["Key"].as<std::string>("");
    p.source=link["Source"].as<std::string>("");
    p.revision=link["Revision"].as<std::string>("");
    p.baseline=link["Base"].as<std::string>("");
    if(p.key.size()>64 || p.source.size()>1024 || p.revision.size()>64 ||
       p.baseline.size()>1024*1024 || p.source.find('\0')!=std::string::npos)
        throw std::runtime_error("Invalid prefab metadata");
}

static void ReadLight(const YAML::Node& node,GameObject* obj)
{
    auto lamp=node["LightComponent"];
    if(!lamp)return;
    auto owned=std::make_unique<LightComponent>();
    auto& d=owned->data;
    d.type=lamp["Type"].as<int>();
    d.enabled=lamp["Enabled"].as<bool>()?1:0;
    d.power=lamp["Power"].as<float>();
    d.radius=lamp["Radius"].as<float>();
    d.cone=lamp["Cone"].as<float>();
    d.color=lamp["Color"].as<DirectX::XMFLOAT3>();
    if(d.type<0 || d.type>2 || !(d.power>=0 && d.power<=500 && d.radius>=.1f && d.radius<=1000 &&
        d.cone>=0 && d.cone<=.98f && d.color.x>=0 && d.color.x<=1 && d.color.y>=0 && d.color.y<=1 &&
        d.color.z>=0 && d.color.z<=1))throw std::runtime_error("Invalid object light");
    obj->AddComponent(owned.get());owned.release();
}
bool SceneSerializer::Deserialize(const std::string& filePath, Scene* pScene, Subject* observerSource)
try
{
    replacements.clear();
    error="Scene validation failed. Check file size, version and object links.";
    if (!pScene) return false;
    std::ifstream stream(filePath,std::ios::binary | std::ios::ate);
    if (!stream || stream.tellg() <= 0 || stream.tellg() > 128*1024*1024) return false;
    stream.seekg(0);
    return Read(stream,pScene,observerSource);
}
catch (const std::exception& ex) {error=ex.what();return false;}

bool SceneSerializer::RestoreSnapshot(const std::string& bytes,Scene& target)
try
{
    replacements.clear();
    error="Runtime snapshot failed validation.";
    if(bytes.empty() || bytes.size()>128u*1024u*1024u)return false;
    std::istringstream input(bytes);
    return Read(input,&target,nullptr);
}
catch (const std::exception& ex) {error=ex.what();return false;}

bool SceneSerializer::Read(std::istream& stream,Scene* pScene,Subject* observerSource)
try
{
    assets.Load();
    const auto data=YAML::Load(stream);
    if (!data["Scene"] || !data["GameObjects"].IsSequence()) return false;
    if(data["GameObjects"].size()>100000)return false;
    const bool usesIds=data["GameObjects"].size() && data["GameObjects"][size_t(0)]["ObjectId"].IsDefined();
    if (data["Format"] && data["Format"].as<int>()!=3) return false;
    SceneLoadScope resources;
    Subject observers;
    Scene candidate;
    candidate.m_Name=data["Scene"].as<std::string>();
    if (data["Lighting"]) candidate.SetLighting(DecodeLighting(data["Lighting"]));
    if (data["Shadows"]) candidate.EnableShadows(data["Shadows"].as<bool>());
    std::unordered_map<GameObject::Id,GameObject*> ids;
    std::vector<std::pair<GameObject*,GameObject::Id>> links;
    for (YAML::detail::iterator_value yamlGO : data["GameObjects"])
    {
        if (!yamlGO["NameComponent"] || !yamlGO["TransformComponent"]) return false;
        auto owned=std::make_unique<GameObject>("");
        auto* pGO=owned.get();
        if(usesIds!=yamlGO["ObjectId"].IsDefined() || (!usesIds && yamlGO["ParentId"]))return false;
        if(yamlGO["ObjectId"]){
            auto id=yamlGO["ObjectId"].as<GameObject::Id>();
            if(!id || id>0x7fffffffffffffffULL || !ids.emplace(id,pGO).second) return false;
            pGO->m_id=id;
            if(yamlGO["ParentId"]) links.emplace_back(pGO,yamlGO["ParentId"].as<GameObject::Id>());
            if(yamlGO["Folder"])pGO->folder=yamlGO["Folder"].as<std::string>();
            pGO->hidden=yamlGO["Hidden"].as<bool>(false);
            pGO->locked=yamlGO["Locked"].as<bool>(false);
            pGO->favourite=yamlGO["Favourite"].as<bool>(false);
        }
        ReadPrefabLink(yamlGO,*pGO);
        DeserializeNameComponent(yamlGO,pGO);
        DeserializeTransformComponent(yamlGO,pGO);
        DeserializeCameraComponent(yamlGO,pGO);
        ReadLight(yamlGO,pGO);
        ReadRegistered(yamlGO,*pGO);
        DeserializeModelComponent(yamlGO,pGO,&observers);
        DeserializeTerrainGeneratorComponent(yamlGO,pGO);
        candidate.AddGameObject(owned.release());
        auto matrix=pGO->GetComponent<TransformComponent>()->WorldNow();
        if(DirectX::XMMatrixIsNaN(matrix)||DirectX::XMMatrixIsInfinite(matrix))return false;
        pGO->Initialize();
        pGO->PostInitialize();
        // Model initialization enables new meshes. Explicit scene values take precedence.
        DeserializeRenderComponent(yamlGO,pGO);
        if (auto* model=pGO->GetComponent<ModelComponent>())
        {
            auto* mesh=model->GetMesh();
            if (!mesh || !mesh->GetIBuffer() || !mesh->GetVBuffer() || !model->GetMaterial()->GetEffect()) return false;
        }
    }
    for(auto& link:links){
        auto found=ids.find(link.second);
        if(found==ids.end() || !link.first->Reparent(found->second,false)) return false;
    }
    bool hasActiveCamera=false;
    for(auto* object:candidate.GetObjects()){
        if(auto* lens=object->GetComponent<CameraComponent>();lens && lens->activeInGame){
            if(hasActiveCamera)return false;
            hasActiveCamera=true;
        }
        unsigned depth=0;
        for(auto* node=object->Parent();node;node=node->Parent()) if(++depth>128) return false;
        const auto matrix=object->GetComponent<TransformComponent>()->WorldNow();
        if(DirectX::XMMatrixIsNaN(matrix)||DirectX::XMMatrixIsInfinite(matrix))return false;
        object->FixedUpdate(0.f);
    }
    Locator::ProvideResourceService(resources.original);
    // Rejected scenes must not advance the global allocator to untrusted IDs.
    for(const auto& item:ids)if(item.first>=GameObject::serial.load())GameObject::serial.store(item.first+1);
    resources.original->AdoptSceneResources(resources.staged);
    if (observerSource) observerSource->SwapObservers(observers);
    pScene->m_Name.swap(candidate.m_Name);
    pScene->m_contents.swap(candidate.m_contents);
    pScene->m_pGameObjects.swap(candidate.m_pGameObjects);
    pScene->SetLighting(candidate.GetLighting());
    pScene->EnableShadows(candidate.AreShadowsEnabled());
    for (auto* object : pScene->m_pGameObjects) object->SetParentScene(pScene);
    error.clear();
    return true;
}
catch (const std::exception& ex) {error=ex.what();return false;}

GameObject* SceneSerializer::DuplicateBranch(Scene& scene,GameObject* root)
{
    if(!root)return {};
    return PasteBranch(scene,CopyBranch(scene,root),root->Parent());
}

std::string SceneSerializer::CopyBranch(Scene& scene,GameObject* root)
try
{
    if(!root || root->GetParentScene()!=&scene || root->GetToBeRemoved())return {};
    assets.Load();
    std::vector<GameObject*> originals{root};
    std::unordered_map<GameObject*,std::vector<GameObject*>> children;
    for(auto* node:scene.GetObjects())if(node->Parent() && !node->GetToBeRemoved())children[node->Parent()].push_back(node);
    for(size_t i=0;i<originals.size();++i){
        auto found=children.find(originals[i]);
        if(found!=children.end())originals.insert(originals.end(),found->second.begin(),found->second.end());
    }
    YAML::Emitter out;
    out.SetFloatPrecision(9);
    out<<YAML::BeginSeq;
    for(auto* obj:originals){
        auto* model=obj->GetComponent<ModelComponent>();
        if(model && !dynamic_cast<Material_Basic*>(model->GetMaterial()))return {};
        SerializeGameObject(out,obj);
    }
    out<<YAML::EndSeq;
    if(!out.good())return {};
    if(out.size()>64u*1024u*1024u)return {};
    return std::string(out.c_str(),out.size());
}
catch(const std::exception&){return {};}

GameObject* SceneSerializer::PasteBranch(Scene& scene,const std::string& payload,GameObject* parent,bool prefabInstance)
try
{
    if(payload.empty())return {};
    assets.Load();
    auto data=YAML::Load(payload);
    if(!data.IsSequence() || !data.size())return {};
    SceneLoadScope resources;
    std::vector<std::unique_ptr<GameObject>> copies;
    std::unordered_map<GameObject::Id,GameObject*> lookup;
    for(YAML::detail::iterator_value node:data){
        const auto id=node["ObjectId"].as<GameObject::Id>();
        auto owned=std::make_unique<GameObject>("");
        auto* obj=owned.get();
        obj->SetParentScene(&scene);
        obj->hidden=node["Hidden"].as<bool>(false);
        if(node["Folder"])obj->folder=node["Folder"].as<std::string>();
        ReadPrefabLink(node,*obj);
        if(!prefabInstance && copies.empty())obj->prefab.key.clear();
        DeserializeNameComponent(node,obj);
        if(prefabInstance){
            obj->locked=node["Locked"].as<bool>(false);
            obj->favourite=node["Favourite"].as<bool>(false);
        }else obj->GetComponent<NameComponent>()->SetName(obj->GetComponent<NameComponent>()->GetName()+" copy "+std::to_string(obj->ObjectId()));
        DeserializeTransformComponent(node,obj);
        DeserializeCameraComponent(node,obj);
        if(auto* lens=obj->GetComponent<CameraComponent>();lens && !prefabInstance)lens->activeInGame=false;
        ReadLight(node,obj);
        ReadRegistered(node,*obj);
        DeserializeModelComponent(node,obj,nullptr);
        DeserializeTerrainGeneratorComponent(node,obj);
        if(!obj->Reparent(copies.empty()?parent:lookup.at(node["ParentId"].as<GameObject::Id>()),false))return {};
        obj->Initialize();obj->PostInitialize();
        DeserializeRenderComponent(node,obj);
        if(auto* model=obj->GetComponent<ModelComponent>()){
            auto* mesh=model->GetMesh();
            if(!mesh || !mesh->GetIBuffer() || !mesh->GetVBuffer() || !model->GetMaterial()->GetEffect())return {};
        }
        lookup[id]=obj;
        copies.push_back(std::move(owned));
    }
    auto* first=copies.front().get();
    scene.m_pGameObjects.reserve(scene.m_pGameObjects.size()+copies.size());
    Locator::ProvideResourceService(resources.original);
    resources.original->AppendSceneResources(resources.staged);
    for(auto& obj:copies)scene.AddGameObject(obj.release());
    return first;
}
catch(const std::exception&){return {};}

void SceneSerializer::SerializeGameObject(YAML::Emitter& out, GameObject* pGameObject)
{
	out << YAML::BeginMap;
	out << YAML::Key << "ObjectId" << YAML::Value << pGameObject->ObjectId();
    const auto& link=pGameObject->prefab;
    if(!link.source.empty() || !link.key.empty()){
        out<<YAML::Key<<"Prefab"<<YAML::Value<<YAML::BeginMap
           <<YAML::Key<<"Key"<<YAML::Value<<link.key
           <<YAML::Key<<"Source"<<YAML::Value<<link.source
           <<YAML::Key<<"Revision"<<YAML::Value<<link.revision
           <<YAML::Key<<"Base"<<YAML::Value<<link.baseline<<YAML::EndMap;
    }
    WriteRegistered(out,*pGameObject);
    if(auto* light=pGameObject->GetComponent<LightComponent>()){
        const auto& d=light->data;
        out<<YAML::Key<<"LightComponent"<<YAML::Value<<YAML::BeginMap
           <<YAML::Key<<"Type"<<YAML::Value<<d.type<<YAML::Key<<"Enabled"<<YAML::Value<<(d.enabled!=0)
           <<YAML::Key<<"Power"<<YAML::Value<<d.power<<YAML::Key<<"Radius"<<YAML::Value<<d.radius
           <<YAML::Key<<"Cone"<<YAML::Value<<d.cone<<YAML::Key<<"Color"<<YAML::Value<<d.color<<YAML::EndMap;
    }
    if(pGameObject->Parent()) out << YAML::Key << "ParentId" << YAML::Value << pGameObject->Parent()->ObjectId();
    if(pGameObject->customPivot)out<<YAML::Key<<"EditorPivot"<<YAML::Value<<pGameObject->editorPivot;
    if(!pGameObject->folder.empty())out << YAML::Key << "Folder" << YAML::Value << pGameObject->folder;
    out << YAML::Key << "Hidden" << YAML::Value << pGameObject->hidden;
    out << YAML::Key << "Locked" << YAML::Value << pGameObject->locked;
    if(pGameObject->favourite)out << YAML::Key << "Favourite" << YAML::Value << true;

	std::string name{};
	if (pGameObject->HasComponent<NameComponent>())
	{
		NameComponent* pNameComponent{ pGameObject->GetComponent<NameComponent>() };
		name = pNameComponent->GetName();
		SerializeNameComponent(out, pNameComponent);		
	}
	if (pGameObject->HasComponent<TransformComponent>())
	{
		TransformComponent* pTransformComponent{ pGameObject->GetComponent<TransformComponent>() };
		SerializeTransformComponent(out, pTransformComponent);		
	}
	if (pGameObject->HasComponent<CameraComponent>())
	{
		CameraComponent* pCameraComponent{ pGameObject->GetComponent<CameraComponent>() };
		SerializeCameraComponent(out, pCameraComponent);
	}
	if (pGameObject->HasComponent<RenderComponent>())
	{
		RenderComponent* pRenderComponent{ pGameObject->GetComponent<RenderComponent>() };
		SerializeRenderComponent(out, pRenderComponent);
	}
	if (pGameObject->HasComponent<ModelComponent>())
	{
		ModelComponent* pModelComponent{ pGameObject->GetComponent<ModelComponent>() };
		SerializeModelComponent(out, pModelComponent, name);
	}
	if (pGameObject->HasComponent<TerrainGeneratorComponent>())
	{
		TerrainGeneratorComponent* pTerrainGeneratorComponent{ pGameObject->GetComponent<TerrainGeneratorComponent>() };
		SerializeTerrainGeneratorComponent(out, pTerrainGeneratorComponent);
	}

	out << YAML::EndMap;
}
void SceneSerializer::SerializeNameComponent(YAML::Emitter& out, NameComponent* pNameComponent)
{
	out << YAML::Key << "NameComponent";
	out << YAML::BeginMap;
	out << YAML::Key << "Name" << YAML::Value << pNameComponent->m_Name;
	out << YAML::EndMap;
}
void SceneSerializer::SerializeTransformComponent(YAML::Emitter& out, TransformComponent* pTransformComponent)
{
	out << YAML::Key << "TransformComponent";
	out << YAML::BeginMap;

	out << YAML::Key << "LocalPosition" << YAML::Value << pTransformComponent->m_Position;
	out << YAML::Key << "LocalRotation" << YAML::Value << pTransformComponent->GetRotation(false);
    out << YAML::Key << "RotationRadians" << YAML::Value << pTransformComponent->m_Rotation;
	out << YAML::Key << "LocalScale" << YAML::Value << pTransformComponent->m_Scale;

	out << YAML::Key << "WorldPosition" << YAML::Value << pTransformComponent->m_WorldPosition;
	out << YAML::Key << "WorldRotation" << YAML::Value << pTransformComponent->m_WorldRotation;
	out << YAML::Key << "WorldScale" << YAML::Value << pTransformComponent->m_WorldScale;

	out << YAML::Key << "Forward" << YAML::Value << pTransformComponent->m_Forward;
	out << YAML::Key << "Right" << YAML::Value <<	pTransformComponent->m_Right;
	out << YAML::Key << "Up" << YAML::Value <<		pTransformComponent->m_Up;
	out << YAML::Key << "WorldUp" << YAML::Value << pTransformComponent->m_WorldUp;

	out << YAML::Key << "World" << YAML::Value << pTransformComponent->m_World;

	out << YAML::EndMap;
}
void SceneSerializer::SerializeCameraComponent(YAML::Emitter& out, CameraComponent* pCameraComponent)
{
	out << YAML::Key << "CameraComponent";
	out << YAML::BeginMap;
	out << YAML::Key << "Preview" << YAML::Value << pCameraComponent->previewEnabled;
    out << YAML::Key << "ActiveInGame" << YAML::Value << pCameraComponent->activeInGame;
    out << YAML::Key << "OrthoHeight" << YAML::Value << pCameraComponent->OrthoHeight();
    out << YAML::Key << "IsMainCamera" << YAML::Value << pCameraComponent->m_IsSceneCamera;

	out << YAML::Key << "Near" << YAML::Value << pCameraComponent->m_Near;
	out << YAML::Key << "Far" << YAML::Value << pCameraComponent->m_Far;
	out << YAML::Key << "FOV" << YAML::Value << pCameraComponent->m_FOV;

	out << YAML::Key << "View" << YAML::Value << pCameraComponent->m_View;
	out << YAML::Key << "Projection" << YAML::Value << pCameraComponent->m_Projection;
	out << YAML::Key << "ViewProjection" << YAML::Value << pCameraComponent->m_ViewProjection;
	out << YAML::Key << "ViewInverse" << YAML::Value << pCameraComponent->m_ViewInverse;
	out << YAML::Key << "ViewProjectionInverse" << YAML::Value << pCameraComponent->m_ViewProjectionInverse;
	out << YAML::EndMap;
}
void SceneSerializer::SerializeRenderComponent(YAML::Emitter& out, RenderComponent* pRenderComponent)
{
	out << YAML::Key << "RenderComponent";
	out << YAML::BeginMap;
	out << YAML::Key << "RenderComponent" << YAML::Value << int(pRenderComponent->m_CanRenderComponent);
	out << YAML::EndMap;
}
void SceneSerializer::SerializeModelComponent(YAML::Emitter& out, ModelComponent* pModelComponent, const std::string& name)
{
	out << YAML::Key << "ModelComponent";
	out << YAML::BeginMap;

	SerializeMesh(out, pModelComponent, name);
	SerializeMaterial(out, pModelComponent);
	if (dynamic_cast<Material_ProcGen*>(pModelComponent->GetMaterial())) SerializeTexture(out, pModelComponent);
	out << YAML::Key << "FilePath" << YAML::Value << pModelComponent->GetFilePath();

	out << YAML::EndMap;
}
void SceneSerializer::SerializeTerrainGeneratorComponent(YAML::Emitter& out, TerrainGeneratorComponent* pTerrainGeneratorComponent)
{
	out << YAML::Key << "TerrainGeneratorComponent";
	out << YAML::BeginMap;

	out << YAML::Key << "Seed" << YAML::Value << pTerrainGeneratorComponent->m_Seed;
	out << YAML::Key << "Octaves" << YAML::Value << pTerrainGeneratorComponent->m_Octaves;
	out << YAML::Key << "Lacunarity" << YAML::Value << pTerrainGeneratorComponent->m_Lacunarity;
	out << YAML::Key << "Scale" << YAML::Value << pTerrainGeneratorComponent->m_Scale;
	out << YAML::Key << "Persistence" << YAML::Value << pTerrainGeneratorComponent->m_Persistence;
	out << YAML::Key << "Mapsize" << YAML::Value << pTerrainGeneratorComponent->m_MapSize;

	out << YAML::EndMap;
}

void SceneSerializer::SerializeMesh(YAML::Emitter& out, ModelComponent* pModelComponent, const std::string& /*name*/)
{
	Mesh* pMesh{ pModelComponent->m_pMesh };
    if (!pMesh) throw std::runtime_error("Missing mesh");
	
	out << YAML::Key << "Mesh" << YAML::Value;
	out << YAML::BeginMap;
	const std::string& filePath{ pMesh->m_FilePath };
	if (filePath == "")
	{
        if(const auto* skin=pMesh->Skin()){
            out << YAML::Key << "Skin" << YAML::Value << EncodeSkin(*skin);
            out << YAML::Key << "Vertices" << YAML::Value << Payload(skin->bind);
        }else{
            const auto vertices=ReadBufferData<Vertex_Input>(pMesh->m_pVBuffer,
                pMesh->m_AmountVertices*sizeof(Vertex_Input),pMesh->m_AmountVertices);
            out << YAML::Key << "Vertices" << YAML::Value << Payload(vertices);
        }

		// Get the actual indices from the Indexbuffer
		ID3D11Buffer* pIBuffer{ pMesh->m_pIBuffer };
		size_t sizeIBuffer{ pMesh->m_AmountIndices * sizeof(uint32_t) };
		const std::vector<uint32_t>& indices{ ReadBufferData<uint32_t>(pIBuffer, sizeIBuffer, pMesh->m_AmountIndices) };
		
		// Keep generated geometry in the scene. Object labels never form paths.
        if (!pMesh->terrainGrid.empty()) out << YAML::Key << "Grid33" << YAML::Value << true;
        out << YAML::Key << "Layout" << YAML::Value << "VertexInput22f-LE-v1";
        static_assert(sizeof(Vertex_Input)==22*sizeof(float), "Update scene vertex layout version");
        out << YAML::Key << "Indices" << YAML::Value << Payload(indices);
	}
	else
	{
        const auto& source=pModelComponent->GetFilePath();
        const auto current=AssetLinks::Resolve(source.empty()?pMesh->m_FilePath:source);
        out << YAML::Key << "FilePath" << YAML::Value << current;
        const auto id=assets.Token(current);
        if(!id.empty())out<<YAML::Key<<"MeshId"<<YAML::Value<<id;
	}

	out << YAML::EndMap;
}
void SceneSerializer::SerializeMaterial(YAML::Emitter& out, ModelComponent* pModelComponent)
{
	Material* pMaterial{ pModelComponent->m_pMaterial };	
	if (const auto* surface=dynamic_cast<Material_Basic*>(pMaterial))
    {
        const auto& v=surface->GetSurface();
        YAML::Node entry;
        entry["MaterialType"]="Basic";
        entry["MaterialName"]=surface->GetName();
        entry["Roughness"]=v.roughness;
        entry["Metallic"]=v.metallic;
        entry["Emission"]=v.emission;
        entry["Weathering"]=v.weathering;
        entry["Opacity"]=v.opacity;
        entry["Water"]=v.water;
        entry["Coarse"]=v.coarseIndices;
        for (auto point:v.scatter) entry["Scatter"].push_back(std::vector<float>{point.x,point.y,point.z,point.w});
        auto texture=[&](const std::string& slot,const std::string& path){
            const auto current=AssetLinks::Resolve(path);
            entry[slot]=current;
            auto id=assets.Token(current);
            if(!id.empty())entry[slot+"Id"]=id;
        };
        texture("BaseMap",v.baseColor);
        texture("MRMap",v.metallicRoughness);
        texture("NormalMap",v.normal);
        out << YAML::Key << "Material" << YAML::Value << entry;
        return;
    }
    if (!dynamic_cast<Material_ProcGen*>(pMaterial)) throw std::runtime_error("Unknown material type");
    Material_ProcGen* pMaterialPCG{ CastMaterial<Material_ProcGen>(pMaterial) };

	out << YAML::Key << "Material" << YAML::Value;
	out << YAML::BeginMap;
	out << YAML::Key << "MaterialType" << YAML::Value << typeid(Material_ProcGen).name();
	out << YAML::Key << "MaterialName" << YAML::Value << pMaterialPCG->m_Name;
	out << YAML::Key << "MaterialPath" << YAML::Value << pMaterialPCG->m_AssetPath;
	out << YAML::EndMap;
}
void SceneSerializer::SerializeTexture(YAML::Emitter& out, ModelComponent* pModelComponent)
{
	Material* pMaterial{ pModelComponent->m_pMaterial };
	Material_ProcGen* pMaterialPCG{ CastMaterial<Material_ProcGen>(pMaterial) };
	const std::vector<Texture*> pTextures{ pMaterialPCG->m_pTextures };

	out << YAML::Key << "Textures" << YAML::Value;
	out << YAML::Flow;
	out << YAML::BeginSeq; 
	const size_t textureCount{ pTextures.size() };
	for (size_t i = 0; i < textureCount; ++i)
	{
		out << pTextures[i]->m_Path;
	}
	out << YAML::EndSeq;
}

void SceneSerializer::SerializeID3D11Buffer_Vertices(YAML::Emitter& out, const std::string& bufferName, uint32_t typeAmount, Mesh* pMesh)
{
	// Reference: https://www.gamedev.net/forums/topic/608576-writing-a-d3dx11buffer-to-a-file/
	// Reference: https://stackoverflow.com/questions/62563764/read-back-vertex-buffers-from-gpu-in-directx-11-and-get-vertices
	out << YAML::Key << bufferName << YAML::Value;
	out << YAML::BeginMap;

	ID3D11Buffer* pBuffer{ pMesh->GetVBuffer() };
	size_t size{ typeAmount * sizeof(Vertex_Input) };
	const std::vector<Vertex_Input>& vertices{ ReadBufferData<Vertex_Input>(pBuffer, size, typeAmount) };

	for (size_t i = 0; i < typeAmount; ++i)
	{
		const Vertex_Input& localVertex{ vertices[i] };

		out << YAML::Key << "Position" << YAML::Value << localVertex.Position;
		out << YAML::Key << "Color" << YAML::Value << localVertex.Color;
		out << YAML::Key << "UV" << YAML::Value << localVertex.UV;
		out << YAML::Key << "InstancePos" << YAML::Value << localVertex.InstancePos;
		out << YAML::Key << "InstanceLengthV1" << YAML::Value << localVertex.InstanceLengthV1;
		out << YAML::Key << "InstanceLengthV2" << YAML::Value << localVertex.InstanceLengthV2;
	}
	
	out << YAML::EndMap;
}
void SceneSerializer::SerializeID3D11Buffer_Indicies(YAML::Emitter& out, const std::string& bufferName, uint32_t typeAmount, Mesh* pMesh)
{
	// Reference: https://www.gamedev.net/forums/topic/608576-writing-a-d3dx11buffer-to-a-file/
	// Reference: https://stackoverflow.com/questions/62563764/read-back-vertex-buffers-from-gpu-in-directx-11-and-get-vertices
	out << YAML::Key << bufferName << YAML::Value;
	out << YAML::BeginMap;

	ID3D11Buffer* pBuffer{ pMesh->GetIBuffer() };
	size_t size{ typeAmount * sizeof(uint32_t) };
	std::vector<uint32_t> indices{ ReadBufferData<uint32_t>(pBuffer, size, typeAmount) };

	for (size_t i = 0; i < typeAmount; ++i)
	{
		out << YAML::Key << "Index" << YAML::Value << indices[i];
	}

	out << YAML::EndMap;
}

// --------------------
// Deserializing
// --------------------
void SceneSerializer::DeserializeNameComponent(const YAML::detail::iterator_value& yamlGO, GameObject* pGO)
{
	// ------------------------------------------------------------------------------------------------------------
	// Name Component
	// ------------------------------------------------------------------------------------------------------------
	// ------------------------------------------------------------------------------------------------------------
	/** Get */	
	const YAML::Node nameComponent = yamlGO["NameComponent"];
	if (nameComponent)
	{
		/** Gather */
		const std::string name{ nameComponent["Name"].as<std::string>() };

		/** Create */
		NameComponent* pNameComponent = pGO->GetComponent<NameComponent>();

		/** Add */
		pNameComponent->m_Name = name;
	}
	
}
void SceneSerializer::DeserializeTransformComponent(const YAML::detail::iterator_value& yamlGO, GameObject* pGO)
{
	// ------------------------------------------------------------------------------------------------------------
	// Transform Component
	// ------------------------------------------------------------------------------------------------------------
	// ------------------------------------------------------------------------------------------------------------
	/** Get */
	YAML::Node transformComponent = yamlGO["TransformComponent"];		
	if (transformComponent)
	{
		/** Gather */
		DirectX::XMFLOAT3 position{ transformComponent["LocalPosition"].as<DirectX::XMFLOAT3>() };
		DirectX::XMFLOAT3 worldPosition{ transformComponent["WorldPosition"].as<DirectX::XMFLOAT3>() };
		DirectX::XMFLOAT3 scale{ transformComponent["LocalScale"].as<DirectX::XMFLOAT3>() };
		DirectX::XMFLOAT3 worldScale{ transformComponent["WorldScale"].as<DirectX::XMFLOAT3>() };
		DirectX::XMFLOAT4 rotation{ transformComponent["LocalRotation"].as<DirectX::XMFLOAT4>() };
		DirectX::XMFLOAT4 worldRotation{ transformComponent["WorldRotation"].as<DirectX::XMFLOAT4>() };
		DirectX::XMFLOAT3 forward{ transformComponent["Forward"].as<DirectX::XMFLOAT3>() };
		DirectX::XMFLOAT3 right{ transformComponent["Right"].as<DirectX::XMFLOAT3>() };
		DirectX::XMFLOAT3 up{ transformComponent["Up"].as<DirectX::XMFLOAT3>() };
		DirectX::XMFLOAT3 worldUp{ transformComponent["WorldUp"].as<DirectX::XMFLOAT3>() };
		DirectX::XMFLOAT4X4 world{ transformComponent["World"].as<DirectX::XMFLOAT4X4>() };

		/** Create */
		TransformComponent* pTransformComponent{ pGO->GetComponent<TransformComponent>() };

		/** Add */
		if(yamlGO["EditorPivot"]){
            const auto v=yamlGO["EditorPivot"].as<DirectX::XMFLOAT3>();
            if(!std::isfinite(v.x)||!std::isfinite(v.y)||!std::isfinite(v.z))throw std::runtime_error("Invalid pivot");
            pGO->editorPivot=v;pGO->customPivot=true;
        }
        pTransformComponent->m_Position = position;
		pTransformComponent->m_WorldPosition = worldPosition;
		pTransformComponent->m_Scale = scale;
		pTransformComponent->m_WorldScale = worldScale;
		if (transformComponent["RotationRadians"])
            pTransformComponent->m_Rotation = transformComponent["RotationRadians"].as<DirectX::XMFLOAT4>();
        else
            pTransformComponent->Rotate(rotation.x,rotation.y,rotation.z);
		pTransformComponent->m_WorldRotation = worldRotation;

		pTransformComponent->m_Forward = forward;
		pTransformComponent->m_Right = right;
		pTransformComponent->m_Up = up;
		pTransformComponent->m_WorldUp = worldUp;

		pTransformComponent->m_World = world;
	}
}
void SceneSerializer::DeserializeCameraComponent(const YAML::detail::iterator_value& yamlGO, GameObject* pGO)
{
	// ------------------------------------------------------------------------------------------------------------
	// Camera Component
	// ------------------------------------------------------------------------------------------------------------
	// ------------------------------------------------------------------------------------------------------------
	/** Get */
	YAML::Node cameraComponent = yamlGO["CameraComponent"];	
	if (cameraComponent)
	{
		/** Gather */
		float nearPlane{ cameraComponent["Near"].as<float>() };
		float farPlane{ cameraComponent["Far"].as<float>() };
		float FOV{ cameraComponent["FOV"].as<float>() };
        if (!(nearPlane > 0 && farPlane > nearPlane && std::isfinite(farPlane) &&
              FOV > 0 && FOV < DirectX::XM_PI))
            throw std::runtime_error("Invalid camera projection");
		DirectX::XMFLOAT4X4 view{ cameraComponent["View"].as<DirectX::XMFLOAT4X4>() };
		DirectX::XMFLOAT4X4 projection{ cameraComponent["Projection"].as<DirectX::XMFLOAT4X4>() };
		DirectX::XMFLOAT4X4 viewProjection{ cameraComponent["ViewProjection"].as<DirectX::XMFLOAT4X4>() };
		DirectX::XMFLOAT4X4 viewInverse{ cameraComponent["ViewInverse"].as<DirectX::XMFLOAT4X4>() };
		DirectX::XMFLOAT4X4 viewProjectionInverse{ cameraComponent["ViewProjectionInverse"].as<DirectX::XMFLOAT4X4>() };

		/** Create */
		const bool preview=cameraComponent["Preview"].as<bool>(true);
        const float ortho=cameraComponent["OrthoHeight"].as<float>(0.f);
        if(!std::isfinite(ortho) || ortho<0 || ortho>1000000.f)throw std::runtime_error("Invalid orthographic height");
        const bool active=cameraComponent["ActiveInGame"].as<bool>(false);
        CameraComponent* pCameraComponent{ new CameraComponent() };

		/** Add */
		pCameraComponent->m_Far = farPlane;
		pCameraComponent->m_Near = nearPlane;
		pCameraComponent->m_FOV = FOV;
		pCameraComponent->m_View = view;
		pCameraComponent->m_Projection = projection;
		pCameraComponent->m_ViewProjection = viewProjection;
		pCameraComponent->m_ViewInverse = viewInverse;
		pCameraComponent->m_ViewProjectionInverse = viewProjectionInverse;

		pCameraComponent->previewEnabled=preview;
        pCameraComponent->activeInGame=active;
        pCameraComponent->SetOrthoHeight(ortho);
        pGO->AddComponent(pCameraComponent);
	}
}
void SceneSerializer::DeserializeRenderComponent(const YAML::detail::iterator_value& yamlGO, GameObject* pGO)
{
    // Older scenes without a renderer record keep their initialized default.
    const auto render=yamlGO["RenderComponent"];
    if(render)
        pGO->GetComponent<RenderComponent>()->SetCanRenderComponent(render["RenderComponent"].as<int>()!=0);
}
void SceneSerializer::DeserializeModelComponent(const YAML::detail::iterator_value& yamlGO, GameObject* pGO, Subject* observerSource)
{
    const auto model=yamlGO["ModelComponent"];
    if (!model) return;
    const auto spec=model["Material"];
    const auto geo=model["Mesh"];
    const auto type=spec["MaterialType"].as<std::string>();
    const auto name=spec["MaterialName"].as<std::string>();
    std::unique_ptr<ModelComponent> component;
    if (geo["Layout"])
    {
        if (geo["Layout"].as<std::string>()!="VertexInput22f-LE-v1") throw std::runtime_error("Mesh version");
        auto vertices=Decode<Vertex_Input>(geo["Vertices"],1000000);
        auto indices=Decode<uint32_t>(geo["Indices"],6000000);
        if (indices.size()%3) throw std::runtime_error("Mesh triangles");
        for (auto index : indices)
            if (index>=vertices.size()) throw std::runtime_error("Mesh index");
        for (const auto& vertex : vertices)
        {
            float values[22];
            std::memcpy(values,&vertex,sizeof(values));
            for (float value : values) if (!std::isfinite(value)) throw std::runtime_error("Mesh value");
        }
        auto mesh=std::make_unique<Mesh>();
        if(geo["Skin"]){
            Skeletal::Check(type=="Basic" && !geo["Grid33"].as<bool>(false),"Incompatible skin material");
            RestoreSkin(geo["Skin"],*mesh,vertices);
        }
        mesh->Initialize(vertices,indices);
        if(geo["Grid33"].as<bool>(false))
        {
            if(vertices.size()!=33*33) throw std::runtime_error("Bad terrain grid");
            mesh->terrainGrid=vertices;
        }
        component=std::make_unique<ModelComponent>(mesh.get());
        Locator::GetResourceManagerService()->Store3DMesh(mesh.get(),pGO->GetComponent<NameComponent>()->GetName());
        mesh.release();
    }
    else
    {
        const auto path=ResolvePath(assets.Lookup(geo["MeshId"].as<std::string>(""),geo["FilePath"].as<std::string>()),false);
        if (path.empty()) throw std::runtime_error("Empty asset path");
        component=std::make_unique<ModelComponent>(path);
    }
    if (type=="Basic")
    {
        auto* surface=new Material_Basic();
        surface->SetName(name);
        component->AddMaterial(surface);
        if (FAILED(surface->SetSurfaceProperties(Bounded(spec["Roughness"],0,1),Bounded(spec["Metallic"],0,1))))
            throw std::runtime_error("Material parameters");
        surface->SetEmission(Bounded(spec["Emission"],0,100));
        surface->SetWeathering(Bounded(spec["Weathering"],0,1));
        if (spec["Opacity"] && FAILED(surface->SetOpacity(Bounded(spec["Opacity"],0,1))))
            throw std::runtime_error("Invalid surface opacity");
        std::vector<DirectX::XMFLOAT4> scatter;
        if (spec["Scatter"])
        {
            auto points=spec["Scatter"];
            if(!points.IsSequence() || points.size()>64) throw std::runtime_error("Invalid instance count");
            for(size_t i=0;i<points.size();++i)
            {
                auto xyz=points[i];
                scatter.emplace_back(ReadScalar(xyz[0]),ReadScalar(xyz[1]),ReadScalar(xyz[2]),Bounded(xyz[3],.001f,1000.f));
            }
        }
        const unsigned coarse=spec["Coarse"].as<unsigned>(0);
        if(coarse%3 || (coarse && (!component->GetMesh() || coarse>component->GetMesh()->GetAmountIndices())) ||
           FAILED(surface->SetLandscape(scatter,coarse,spec["Water"].as<bool>(false),geo["Grid33"].as<bool>(false))))
            throw std::runtime_error("Invalid landscape");
        auto texture=[&](const std::string& key){
            return ResolvePath(assets.Lookup(spec[key+"Id"].as<std::string>(""),spec[key].as<std::string>()),true);
        };
        const auto base=texture("BaseMap");
        const auto mr=texture("MRMap");
        const auto normal=texture("NormalMap");
        if ((!base.empty() || !mr.empty() || !normal.empty()) && FAILED(surface->LoadPBRTextures(base,mr,normal)))
            throw std::runtime_error("Material textures");
    }
    else
    {
        if (type!="class Material_ProcGen") throw std::runtime_error("Unsupported material");
        auto textures=model["Textures"].as<std::vector<Texture*>>();
        for (auto* texture : textures)
        {
            if (!texture) throw std::runtime_error("Invalid texture");
            if (observerSource) observerSource->AddObserver(texture);
        }
        auto* material=CreateMaterial(type,textures);
        material->SetName(name);
        component->AddMaterial(material);
    }
    pGO->AddComponent(component.release());
}
void SceneSerializer::DeserializeTerrainGeneratorComponent(const YAML::detail::iterator_value& yamlGO, GameObject* pGO)
{
	// ------------------------------------------------------------------------------------------------------------
	// Terrain Generator Component
	// ------------------------------------------------------------------------------------------------------------
	// ------------------------------------------------------------------------------------------------------------
	/** Get */
	YAML::Node terrainGenComponent = yamlGO["TerrainGeneratorComponent"];
	if (terrainGenComponent)
	{
		/** Gather */
		const size_t seed = terrainGenComponent["Seed"].as<size_t>();
		const size_t octaves = terrainGenComponent["Octaves"].as<size_t>();
		const float lacunarity = terrainGenComponent["Lacunarity"].as<float>();
		const float scale = terrainGenComponent["Scale"].as<float>();
		const float persistence = terrainGenComponent["Persistence"].as<float>();
		const DirectX::XMINT2 mapSIze = terrainGenComponent["Mapsize"].as<DirectX::XMINT2>();

		/** Create */
		TerrainGeneratorComponent* pTerrainGeneratorComponent{ new TerrainGeneratorComponent() };
		pTerrainGeneratorComponent->m_Seed = seed;
		pTerrainGeneratorComponent->m_Octaves = octaves;
		pTerrainGeneratorComponent->m_Lacunarity = lacunarity;
		pTerrainGeneratorComponent->m_Scale = scale;
		pTerrainGeneratorComponent->m_Persistence = persistence;
		pTerrainGeneratorComponent->m_MapSize = mapSIze;

		/** Add */
		pGO->AddComponent(pTerrainGeneratorComponent);
	}
}

Material* SceneSerializer::CreateMaterial(const std::string& name, const std::vector<Texture*> pTextures)
{
	if (name == "class Material_ProcGen")
	{
		Material_ProcGen* pMatPCG{ new Material_ProcGen() };

		const size_t textureCount{ pTextures.size() };
		for (size_t i{}; i < textureCount; ++i)
		{
			pMatPCG->AddTexture(pTextures[i]);
		}

		return pMatPCG;
	}

	return nullptr;
}
std::vector<std::string> AssetLinks::Index::ReferencesIn(const fs::path& document,
        const std::string& bytes,const fs::path& target) const
{
    const YAML::Node root=YAML::Load(bytes);
    if(!root.IsMap())throw std::runtime_error("Invalid document");
    std::vector<std::string> result;
    const auto wanted=Fold(Key(target).generic_string());
    auto check=[&](const std::string& slot,const std::string& token,const std::string& fallback){
        if(fallback.empty() && token.empty())return;
        const auto path=Resolve(Lookup(token,fallback));
        if(Fold(Key(path).generic_string())==wanted)result.push_back(slot);
    };
    if(Fold(document.extension().string())==".prefab" && !root["PrefabVersion"]){
        check("Source",root["sourceId"].as<std::string>(""),
            (document.parent_path()/root["source"].as<std::string>()).generic_string());
        return result;
    }
    const auto objects=root["GameObjects"];
    if(!objects.IsSequence() || (root["Format"] && root["Format"].as<int>()!=3))
        throw std::runtime_error("Unknown scene format");
    for(const auto& item:objects){
        if(const auto link=item["Prefab"])
            check("Prefab instance","",link["Source"].as<std::string>(""));
        const auto model=item["ModelComponent"];
        if(!model)continue;
        const auto name=item["NameComponent"]["Name"].as<std::string>();
        const auto mesh=model["Mesh"];
        if(mesh && mesh["FilePath"])check(name+" / Mesh",mesh["MeshId"].as<std::string>(""),mesh["FilePath"].as<std::string>());
        const auto material=model["Material"];
        if(material["MaterialType"].as<std::string>()=="Basic"){
            for(const std::string slot:{"BaseMap","MRMap","NormalMap"})
                check(name+" / "+slot,material[slot+"Id"].as<std::string>(""),material[slot].as<std::string>());
        }else if(model["Textures"] && model["Textures"].IsSequence()){
            for(const auto& path:model["Textures"])check(name+" / Texture","",path.as<std::string>());
        }else throw std::runtime_error("Unsupported material");
    }
    return result;
}
