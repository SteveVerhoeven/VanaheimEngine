#include "VanaheimPCH.h"
#include "PrefabAsset.h"
#include "Scene.h"
#include "GameObject.h"
#include "SceneSerializer.h"
#include "AssetIndex.h"
#include <yaml-cpp/yaml.h>
#include <memory>
#include <map>
#include <set>
#include <vector>
#include <fstream>
#include <stdexcept>

namespace PrefabAsset {
namespace {
using YAML::Node;
using Id=unsigned long long;
constexpr size_t limit=64u*1024u*1024u;

void Require(bool ok,const char* why){
    if(!ok)throw std::runtime_error(why);
}

// Store only editable properties as the last source revision. In particular,
// runtime matrices, generated vertices and GPU buffers are never duplicated.
Node Properties(const Node& row){
    Node values(YAML::NodeType::Map);
    for(const char* field:{"NameComponent","Components","LightComponent","RenderComponent",
                           "TerrainGeneratorComponent","EditorPivot","Folder","Hidden","Favourite"})
        if(row[field])values[field]=row[field];
    auto fields=[&](const Node& src,Node dst,std::initializer_list<const char*> names){
        for(auto name:names)if(src[name])dst[name]=src[name];
    };
    fields(row["TransformComponent"],values["TransformComponent"],
           {"LocalPosition","LocalScale","RotationRadians"});
    if(row["CameraComponent"])
        fields(row["CameraComponent"],values["CameraComponent"],
               {"Preview","ActiveInGame","OrthoHeight","Near","Far","FOV"});
    if(row["ModelComponent"])
        fields(row["ModelComponent"]["Material"],values["ModelComponent"]["Material"],
               {"Roughness","Metallic","Emission","Weathering","Opacity",
                "BaseMap","BaseMapId","MRMap","MRMapId","NormalMap","NormalMapId"});
    return values;
}

std::string Baseline(const Node& row){
    auto bytes=YAML::Dump(Properties(row));
    Require(bytes.size()<=1024u*1024u,"Prefab properties are too large");
    return bytes;
}

// Three-way merge. Values still equal to the old source inherit the new
// source. Independent vector channels can change on either side.
bool Same(const Node& a,const Node& b,unsigned depth=0){
    Require(depth<16,"Invalid prefab property nesting");
    if(!a || !b)return !a && !b;
    if(a.Type()!=b.Type() || a.size()!=b.size())return false;
    if(a.IsScalar())return a.Scalar()==b.Scalar();
    if(a.IsSequence()){
        for(size_t i=0;i<a.size();++i)if(!Same(a[i],b[i],depth+1))return false;
    }else if(a.IsMap()){
        for(const auto& item:a)if(!Same(item.second,b[item.first.Scalar()],depth+1))return false;
    }
    return true;
}

void Overlay(Node target,const Node& old,const Node& local,unsigned depth=0){
    Require(depth<16 && old.IsMap() && local.IsMap(),"Invalid prefab baseline");
    for(const auto& item:old){
        const auto key=item.first.Scalar();
        if(!local[key])target.remove(key);
    }
    for(const auto& item:local){
        const auto key=item.first.Scalar();
        const Node before=old[key],value=item.second;
        if(Same(before,value))continue;
        if(before && before.IsMap() && value.IsMap() && target[key].IsMap())
            Overlay(target[key],before,value,depth+1);
        else if(before && before.IsSequence() && value.IsSequence() && target[key].IsSequence() &&
                before.size()==value.size() && before.size()==target[key].size()){
            for(size_t i=0;i<value.size();++i)
                if(!Same(before[i],value[i]))target[key][i]=YAML::Clone(value[i]);
        }else target[key]=YAML::Clone(value);
    }
}

struct Branch {
    Node row;
    std::vector<std::unique_ptr<Branch>> children;
    std::string Meta(const char* field)const{
        const Node link=row["Prefab"];
        return link?link[field].as<std::string>(""):"";
    }
};
using Tree=std::unique_ptr<Branch>;
Tree Parse(const Node& sequence){
    Require(sequence.IsSequence() && sequence.size() && sequence.size()<=10000,"Invalid prefab hierarchy");
    std::map<Id,std::pair<Branch*,unsigned>> seen;
    Tree root;
    for(const auto& row:sequence){
        auto branch=std::make_unique<Branch>();
        branch->row.reset(row);
        const auto id=row["ObjectId"].as<Id>();
        Require(id && !seen.count(id) && row["NameComponent"] && row["TransformComponent"],
                "Invalid or duplicate prefab member");
        auto* raw=branch.get();
        unsigned depth=0;
        if(!root)root=std::move(branch);
        else{
            auto parent=seen.find(row["ParentId"].as<Id>());
            Require(parent!=seen.end(),"Invalid prefab parent");
            depth=parent->second.second+1;
            Require(depth<128,"Prefab hierarchy too deep");
            parent->second.first->children.push_back(std::move(branch));
        }
        seen.emplace(id,std::make_pair(raw,depth));
    }
    return root;
}

void Merge(Branch& fresh,Branch& saved){
    const auto baseline=saved.Meta("Base");
    Require(!baseline.empty(),"Missing prefab baseline. Use Revert or save a new prefab.");
    Overlay(fresh.row,YAML::Load(baseline),Properties(saved.row));
    std::map<std::string,Branch*> incoming;
    for(auto& child:fresh.children){
        const auto key=child->Meta("Key");
        Require(!key.empty() && incoming.emplace(key,child.get()).second,"Invalid source member key");
    }
    for(auto& child:saved.children){
        const auto key=child->Meta("Key");
        auto match=incoming.find(key);
        if(key.empty()){
            // A local addition is not part of the asset until Apply.
            fresh.children.push_back(std::move(child));
        }else if(match!=incoming.end()){
            Merge(*match->second,*child);
            incoming.erase(match);
        }else{
            // A source deletion may not silently dispose of an edited object.
            const auto prior=child->Meta("Base");
            Require(child->children.empty() && !prior.empty() &&
                    Same(YAML::Load(prior),Properties(child->row)),
                    "Source removed or moved an edited branch. Save a copy or revert.");
        }
    }
}

// Bookmarks and the active game camera belong to this particular scene.
// Copy them only from the same existing member, never from an asset.
void SceneFlags(Branch& item,const Branch* previous){
    item.row["Favourite"]=previous && previous->row["Favourite"].as<bool>(false);
    if(item.row["CameraComponent"])
        item.row["CameraComponent"]["ActiveInGame"]=previous && previous->row["CameraComponent"] &&
            previous->row["CameraComponent"]["ActiveInGame"].as<bool>(false);
    std::map<std::string,const Branch*> members;
    if(previous)for(const auto& child:previous->children)
        if(child && !child->Meta("Key").empty())members.emplace(child->Meta("Key"),child.get());
    for(auto& child:item.children){
        const auto key=child->Meta("Key");
        if(previous && key.empty())continue; // Local addition, already carries its own state.
        const auto found=members.find(key);
        SceneFlags(*child,found==members.end()?nullptr:found->second);
    }
}

void Flatten(Branch& item,Node out,Id parent=0,unsigned depth=0){
    Require(depth<128 && out.size()<10000,"Expanded prefab is too large");
    const Id id=static_cast<Id>(out.size())+1;
    item.row["ObjectId"]=id;
    if(parent)item.row["ParentId"]=parent;
    else item.row.remove("ParentId");
    out.push_back(item.row);
    for(auto& child:item.children)Flatten(*child,out,id,depth+1);
}

namespace fs=std::filesystem;
constexpr const char* signature="PrefabVersion: 1";
fs::path ProjectPath(const fs::path& input){
    const auto key=AssetLinks::Key(input);
    Require(!key.empty() && key.extension()==".prefab" &&
            key.generic_string().find_first_of(":\r\n")==std::string::npos,
            "Choose a .prefab inside Game/Assets");
    const auto root=fs::canonical("../Game/Assets");
    const auto path=fs::weakly_canonical(root/key);
    const auto relative=path.lexically_relative(root);
    Require(!relative.empty() && !relative.is_absolute() && *relative.begin()!=".." &&
            !fs::is_symlink(root/key),"Invalid prefab path");
    return fs::path("../Game/Assets")/key;
}

struct Resolver {
    std::set<std::string> chain;
    size_t remaining=limit;
    unsigned reads=0;
    std::string Read(const fs::path& path){
        const auto count=fs::file_size(path);
        Require(count>0 && count<=remaining && ++reads<=256,"Prefab dependency limit exceeded");
        remaining-=static_cast<size_t>(count);
        std::string bytes(static_cast<size_t>(count),' ');
        std::ifstream input(path,std::ios::binary);
        Require(bool(input.read(bytes.data(),static_cast<std::streamsize>(count))),"Could not read prefab");
        return bytes;
    }
    Tree Load(const fs::path& requested,const std::string* candidate=nullptr){
        const auto path=ProjectPath(AssetLinks::Resolve(requested.generic_string()));
        const auto source=path.generic_string();
        const auto key=AssetLinks::Fold(source);
        Require(chain.size()<16 && chain.insert(key).second,"Circular or excessively deep prefab reference");
        const auto data=YAML::Load(candidate?*candidate:Read(path));
        Require(data["PrefabVersion"].as<int>()==1,"Unknown prefab version");
        auto root=Parse(data["GameObjects"]);
        const auto revision=data["Revision"].as<std::string>();
        Require(revision.size()==32 && root->Meta("Source").empty(),"Invalid prefab root");
        ResolveChildren(*root);
        root->row["Prefab"]["Source"]=source;
        root->row["Prefab"]["Revision"]=revision;
        chain.erase(key);
        return root;
    }
    void ResolveChildren(Branch& branch){
        branch.row["Prefab"]["Base"]=Baseline(branch.row);
        std::set<std::string> keys;
        for(auto& child:branch.children){
            const auto source=child->Meta("Source");
            const auto key=child->Meta("Key");
            Require(!key.empty() && keys.insert(key).second,"Missing or duplicate member key");
            if(source.empty())ResolveChildren(*child);
            else{
                auto linked=Load(source);
                Merge(*linked,*child);
                linked->row["Prefab"]["Key"]=key;
                child=std::move(linked);
            }
        }
    }
};

void AtomicWrite(const fs::path& path,const std::string& data,bool replace){
    auto temp=path;
    temp+=".writing-"+AssetLinks::ProjectId();
    HANDLE handle=CreateFileW(temp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    Require(handle!=INVALID_HANDLE_VALUE,"Cannot create prefab file");
    DWORD written=0;
    const bool complete=WriteFile(handle,data.data(),static_cast<DWORD>(data.size()),&written,nullptr) &&
                        written==data.size() && FlushFileBuffers(handle);
    CloseHandle(handle);
    if(complete && MoveFileExW(temp.c_str(),path.c_str(),MOVEFILE_WRITE_THROUGH |
                              (replace?MOVEFILE_REPLACE_EXISTING:0)))return;
    DeleteFileW(temp.c_str());
    throw std::runtime_error("Prefab could not be published. Check the name and write access.");
}

Tree Capture(Scene& scene,GameObject& root){
    const auto bytes=SceneSerializer{}.CopyBranch(scene,&root);
    Require(!bytes.empty(),"Cannot capture this branch or material");
    return Parse(YAML::Load(bytes));
}

void Prepare(Branch& branch,bool first,const std::map<Id,GameObject*>& objects,
             std::vector<std::pair<GameObject*,GameObject::PrefabLink>>& links){
    auto* obj=objects.at(branch.row["ObjectId"].as<Id>());
    auto link=obj->prefab;
    if(!first && link.key.empty())link.key=AssetLinks::ProjectId();
    if(!first && !link.source.empty()){
        branch.row["Prefab"]["Key"]=link.key;
        links.emplace_back(obj,std::move(link));
        return; // Retain nested snapshots and their original override baselines.
    }
    branch.row.remove("Prefab");
    if(!first)branch.row["Prefab"]["Key"]=link.key;
    link.baseline=Baseline(branch.row);
    links.emplace_back(obj,std::move(link));
    for(auto& child:branch.children)Prepare(*child,false,objects,links);
}
} // namespace

bool IsHierarchy(const fs::path& path){
    std::ifstream input(path,std::ios::binary);
    std::string header(std::char_traits<char>::length(signature),' ');
    return input.read(header.data(),static_cast<std::streamsize>(header.size())) && header==signature;
}

void Publish(Scene& scene,GameObject& root,const fs::path& requested,bool replace){
    const auto path=ProjectPath(replace?fs::path(AssetLinks::Resolve(root.prefab.source)):requested);
    if(replace){
        Require(!root.prefab.revision.empty() && IsHierarchy(path),"Missing linked prefab");
        const auto prior=Resolver{}.Read(path);
        Require(YAML::Load(prior)["Revision"].as<std::string>()==root.prefab.revision,
                "Source changed. Refresh this instance before applying.");
    }else Require(!fs::exists(path),"That name is taken. Choose a new prefab name.");
    auto branch=Capture(scene,root);
    std::map<Id,GameObject*> objects;
    for(auto* obj:scene.GetObjects())objects.emplace(obj->ObjectId(),obj);
    std::vector<std::pair<GameObject*,GameObject::PrefabLink>> links;
    Prepare(*branch,true,objects,links);
    auto& link=links.front().second;
    link.source=path.generic_string();
    link.revision=AssetLinks::ProjectId();
    Node rows(YAML::NodeType::Sequence);
    Flatten(*branch,rows);
    const auto bytes=std::string(signature)+"\nRevision: "+link.revision+"\nGameObjects: "+
                     "\n"+YAML::Dump(rows)+"\n";
    Require(bytes.size()<=limit,"Prefab exceeds 64 MiB");
    Resolver{}.Load(path,&bytes); // Validate dependencies before touching the previous file.
    AtomicWrite(path,bytes,replace);
    for(auto& entry:links)entry.first->prefab=std::move(entry.second);
}

GameObject* Instantiate(Scene& scene,const fs::path& path,GameObject* previous,bool revert){
    auto branch=Resolver{}.Load(path);
    Tree local;
    if(previous){
        local=Capture(scene,*previous);
        if(!revert)Merge(*branch,*local);
        branch->row["Prefab"]["Key"]=previous->prefab.key;
    }
    SceneFlags(*branch,local.get());
    Node rows(YAML::NodeType::Sequence);
    Flatten(*branch,rows);
    const auto payload=YAML::Dump(rows);
    Require(payload.size()<=limit,"Expanded prefab exceeds 64 MiB");
    auto* created=SceneSerializer{}.PasteBranch(scene,payload,previous?previous->Parent():nullptr,true);
    Require(created!=nullptr,"Could not instantiate prefab. Check components, assets and hierarchy.");
    return created;
}
} // namespace PrefabAsset
