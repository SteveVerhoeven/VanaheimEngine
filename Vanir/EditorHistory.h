#pragma once
#include "Scene.h"
#include "ScenePhysics.h"
#include "Mesh.h"
#include "ComponentRegistry.h"
#include "SceneSerializer.h"
#include "Material_Basic.h"
#include <unordered_map>
#include <unordered_set>
#include <cstring>
#include <deque>

// A revision shares unchanged object records with its predecessor. Geometry stays
// in the resource manager. Only objects outside the live scene belong to parked.
class EditorHistory final {
    using Id=GameObject::Id;
    struct Values {
        DirectX::XMFLOAT3 position,scale,pivot;
        int custom=0,preview=1,light=0;
        int clip=0;
        float speed=1,start=0;
        int loop=1,response=-1;
        float radius=6,fade=.35f,marker=.25f;
        LightProperties lamp{};
        size_t seed=0,octaves=0;
        DirectX::XMINT2 mapSize{};
        float lacunarity=0,noiseScale=0,persistence=0;
        DirectX::XMFLOAT4 rotation;
        float znear=0,zfar=0,fov=0,rough=0,metal=0,opacity=1,emission=0,weather=0;
        bool camera=false,render=false,hidden=false,locked=false;
    };
    struct Record {
        Id id=0,parent=0;
        Values v{};
        // Compare lens extensions by value. Appending a fifth bool to Values
        // introduces tail padding and makes byte comparisons non-deterministic.
        bool activeInGame=false,favourite=false;
        float ortho=0.f;
        std::vector<Components::Snapshot> registered;
        std::string name,folder,albedo,mr,normal;
        GameObject::PrefabLink prefab;
        static Material_Basic* Surface(GameObject* o){
            auto* model=o->GetComponent<ModelComponent>();
            return model?dynamic_cast<Material_Basic*>(model->GetMaterial()):nullptr;
        }
        static Mesh* Animated(GameObject* o){
            auto* model=o->GetComponent<ModelComponent>();
            auto* mesh=model?model->GetMesh():nullptr;
            return mesh && mesh->Skin()?mesh:nullptr;
        }
        explicit Record(GameObject* o){
            if(auto* mesh=Animated(o)){
                const auto& p=mesh->Skin()->playback;
                v.clip=p.clip;v.speed=p.speed;v.start=p.start;v.loop=p.loop;
                v.response=p.response;v.radius=p.radius;v.fade=p.fade;v.marker=p.marker;
            }
            id=o->ObjectId();prefab=o->prefab;
            registered=Components::CaptureAll(*o);
            parent=o->Parent()?o->Parent()->ObjectId():0;
            name=o->GetComponent<NameComponent>()->GetName();folder=o->folder;favourite=o->favourite;
            v.custom=o->customPivot?1:0;v.pivot=o->editorPivot;
            v.hidden=o->hidden;v.locked=o->locked;
            auto* t=o->GetComponent<TransformComponent>();
            v.position=t->GetPosition();v.scale=t->GetScale();v.rotation=t->GetLocalRotationRadians();
            v.render=o->GetComponent<RenderComponent>()->GetCanRenderComponent();
            if(auto* c=o->GetComponent<CameraComponent>()){
                v.camera=true;ortho=c->OrthoHeight();activeInGame=c->activeInGame;v.preview=c->previewEnabled?1:0;v.znear=c->GetNear();v.zfar=c->GetFar();v.fov=c->GetFOV_Radians();
            }
            if(auto* terrain=o->GetComponent<TerrainGeneratorComponent>()){
                v.seed=terrain->GetSeed();v.octaves=terrain->GetOctaves();v.mapSize=terrain->GetMapsize();
                v.lacunarity=terrain->GetLacunarity();v.noiseScale=terrain->GetScale();v.persistence=terrain->GetPersistence();
            }
            if(auto* l=o->GetComponent<LightComponent>()){v.light=1;v.lamp=l->data;}
            if(auto* mat=Surface(o)){
                const auto& s=mat->GetSurface();
                v.rough=s.roughness;v.metal=s.metallic;v.opacity=s.opacity;v.emission=s.emission;v.weather=s.weathering;
                albedo=s.baseColor;mr=s.metallicRoughness;normal=s.normal;
            }
        }
        bool Same(const Record& r) const {
            return prefab==r.prefab && parent==r.parent && id==r.id && activeInGame==r.activeInGame && ortho==r.ortho &&
                !std::memcmp(&v,&r.v,sizeof(v)) &&
                registered==r.registered && name==r.name && folder==r.folder && favourite==r.favourite && albedo==r.albedo && mr==r.mr && normal==r.normal;
        }
        void Apply(GameObject* o) const {
            if(auto* mesh=Animated(o))mesh->SetPlayback({v.clip,v.speed,v.start,v.loop!=0,v.response,v.radius,v.fade,v.marker});
            o->GetComponent<NameComponent>()->SetName(name);
            o->customPivot=v.custom!=0;o->editorPivot=v.pivot;
            o->prefab=prefab;
            o->folder=folder;o->favourite=favourite;o->hidden=v.hidden;o->locked=v.locked;
            Components::RestoreAll(*o,registered);
            auto* t=o->GetComponent<TransformComponent>();
            t->Translate(v.position);t->Scale(v.scale);t->SetLocalRotation(v.rotation);
            o->GetComponent<RenderComponent>()->SetCanRenderComponent(v.render);
            auto* c=o->GetComponent<CameraComponent>();
            if(v.camera){
                if(!c){c=new CameraComponent();o->AddComponent(c);}
                c->previewEnabled=v.preview!=0;c->SetOrthoHeight(ortho);c->activeInGame=activeInGame;c->SetNear(v.znear);c->SetFar(v.zfar);c->SetFOV(v.fov);
            }else if(c)o->RemoveComponent<CameraComponent>();
            if(auto* terrain=o->GetComponent<TerrainGeneratorComponent>()){
                terrain->SetSeed(v.seed);terrain->SetOctaves(v.octaves);terrain->SetMapsize(v.mapSize);
                terrain->SetLacunarity(v.lacunarity);terrain->SetScale(v.noiseScale);terrain->SetPersistence(v.persistence);
            }
            auto* lamp=o->GetComponent<LightComponent>();
            if(v.light){
                if(!lamp){lamp=new LightComponent();o->AddComponent(lamp);}
                lamp->data=v.lamp;
            }else if(lamp)o->RemoveComponent<LightComponent>();
            if(auto* m=Surface(o)){
                m->SetSurfaceProperties(v.rough,v.metal);m->SetEmission(v.emission);
                m->SetWeathering(v.weather);m->SetOpacity(v.opacity);
            }
        }
        bool Maps(GameObject* o) const {
            auto* m=Surface(o);
            if(!m)return true;
            const auto& s=m->GetSurface();
            if(s.baseColor==albedo && s.metallicRoughness==mr && s.normal==normal)return true;
            return SUCCEEDED(m->LoadPBRTextures(albedo,mr,normal));
        }
    };
    using Entry=std::shared_ptr<const Record>;
    struct Revision {
        Id number=0;
        std::string label;
        LightingSettings lights;
        bool shadows=false;
        std::vector<Entry> rows;
    };
    std::deque<Revision> steps;
    std::unordered_map<Id,std::unique_ptr<GameObject>> parked;
    std::weak_ptr<int> contents;
    Scene* scene=nullptr;
    Id sequence=0,saved=0,external=0,savedExternal=0;
    bool pending=false,grouping=false;
    void DiscardRedo(){
        while(steps.size()>cursor+1)steps.pop_back();
    }
    bool LiveSelection(const std::vector<GameObject*>& objects,GameObject* target=nullptr) const {
        if(contents.expired() || objects.empty())return false;
        const auto& live=scene->GetObjects();
        std::unordered_set<GameObject*> wanted(objects.begin(),objects.end());
        if(target)wanted.insert(target);
        // Compare addresses first. A drag may outlive deletion or history pruning.
        for(auto* obj:live)if(!obj->GetToBeRemoved())wanted.erase(obj);
        return wanted.empty();
    }
    std::unordered_set<Id> isolated;
    double nextScan=0;
    size_t cursor=0;
    std::string hint;
    bool parkedSinceTrim=false;
    void Trim(){
        parkedSinceTrim=false;
        while(steps.size()>size_t(limit)+1){
            if(cursor){steps.pop_front();--cursor;}else steps.pop_back();
        }
        if(!parked.empty()){
            std::unordered_set<Id> needed;
            for(auto& step:steps){
                for(auto& row:step.rows)if(parked.count(row->id))needed.insert(row->id);
                if(needed.size()==parked.size())return;
            }
            for(auto i=parked.begin();i!=parked.end();)if(!needed.count(i->first))i=parked.erase(i);else ++i;
        }
    }
    void Park(GameObject* obj){
        parkedSinceTrim=true;
        obj->m_lifetime.reset();
        parked[obj->ObjectId()].reset(obj);
    }
public:
    bool show=false;
    int limit=64;
    std::string message,clipboard;
    Id RevisionId() const {return steps.empty()?0:steps[cursor].number;}
    bool Dirty() const {return RevisionId()!=saved || external!=savedExternal;}
    // Geometry replacement is not a replayable property. Undo must not mark it saved.
    void MarkExternal(){
        ++external;pending=true;
        if(Can(true)){DiscardRedo();Trim();}
    }
    Id ExternalId() const {return external;}
    void MarkSaved(){saved=RevisionId();savedExternal=external;}
    void MarkRecovered(){saved=0;}
    void Bind(Scene* next){
        if(next && !contents.expired() && next->Contents().lock()==contents.lock())return;
        if(!contents.expired())ClearIsolation();
        isolated.clear();
        scene=next;contents=scene?scene->Contents():std::weak_ptr<int>{};
        steps.clear();parked.clear();cursor=0;pending=false;nextScan=0;
        hint.clear();message.clear();Commit();MarkSaved();
    }
    // The clipboard owns scalar values, never object/component pointers. Validate
    // target membership first, then use the same dependency rules as Play.
    template<class Schema>
    bool PasteProperties(const Schema& schema,const Components::Snapshot& clip,
                         const std::vector<GameObject*>& selection){
        if(!LiveSelection(selection) || clip.type!=schema.key)return false;
        std::vector<std::pair<GameObject*,Components::Snapshot>> targets;
        for(auto* obj:selection){
            if(obj->locked || !obj->HasComponent<TransformComponent>())continue;
            if(auto* part=schema.Find(*obj))targets.emplace_back(obj,Components::Capture(schema,*part));
        }
        if(targets.empty())return false;
        bool valid=false;
        Group("Paste properties",[&]{
            try{
                for(auto& row:targets)
                    if(!Components::Assign(schema,*schema.Find(*row.first),clip))
                        throw std::runtime_error("Invalid component values.");
                ScenePhysics validation(*scene);
                valid=true;
            }catch(const std::exception& e){
                for(auto& row:targets)Components::Assign(schema,*schema.Find(*row.first),row.second);
                message=std::string("Paste cancelled. ")+e.what();
                show=true;
            }
        });
        return valid;
    }
    bool SetHidden(const std::vector<GameObject*>& objects,bool hidden){
        if(!LiveSelection(objects))return false;
        Group(hidden?"Hide in editor":"Show in editor",[&]{
            for(auto* obj:objects)obj->hidden=hidden;
        });
        return true;
    }
    bool SetLock(GameObject* root,bool state,bool branch){
        if(!LiveSelection({root}))return false;
        Group(state?"Lock editing":"Unlock editing",[&]{
            root->locked=state;
            if(branch)for(auto* obj:scene->GetObjects())
                for(auto* p=obj->Parent();p;p=p->Parent())if(p==root){obj->locked=state;break;}
        });
        return true;
    }
    bool SetFolder(const std::vector<GameObject*>& selection,const std::string& path){
        if(!LiveSelection(selection))return false;
        if(!path.empty() && (path.front()=='/' || path.back()=='/' ||
            path.find("//")!=std::string::npos || std::count(path.begin(),path.end(),'/')>=16))return false;
        bool eligible=false;
        Group(path.empty()?"Remove from folder":"Assign folder",[&]{
            for(auto* obj:selection)if(!obj->Parent() && !obj->locked){
                obj->folder=path;
                eligible=true;
            }
        });
        return eligible;
    }
    bool ToggleFavourite(Id id){
        if(contents.expired())return false;
        for(auto* obj:scene->GetObjects())if(obj->ObjectId()==id && !obj->GetToBeRemoved()){
            Group(obj->favourite?"Remove favourite":"Add favourite",[&]{obj->favourite=!obj->favourite;});
            return true;
        }
        return false;
    }
    bool Isolated() const {return !isolated.empty();}
    void ClearIsolation(){
        isolated.clear();
        if(!contents.expired())for(auto* obj:scene->GetObjects())obj->m_filtered=false;
        for(auto& obj:parked)obj.second->m_filtered=false;
    }
    void UpdateIsolation(){
        if(!Isolated() || contents.expired())return;
        bool any=false;
        for(auto* obj:scene->GetObjects()){
            obj->m_filtered=true;
            for(auto* node=obj;node;node=node->Parent())if(isolated.count(node->ObjectId())){
                obj->m_filtered=false;any=true;break;
            }
        }
        if(!any)ClearIsolation();
    }
    void ToggleIsolation(const std::vector<GameObject*>& objects){
        if(Isolated()){ClearIsolation();return;}
        for(auto* obj:objects)isolated.insert(obj->ObjectId());
        UpdateIsolation();
    }
    // A project move applies across the undo stack. Keep unchanged records shared.
    void Relink(const std::filesystem::path& oldPath,const std::filesystem::path& newPath){
        const auto key=AssetLinks::Key(oldPath);
        auto matches=[&](const std::string& p){return !p.empty() && AssetLinks::Key(p)==key;};
        std::unordered_map<Entry,Entry> visited;
        for(auto& step:steps)for(auto& row:step.rows){
            auto& current=visited[row];
            if(!current){
                current=row;
                if(matches(row->prefab.source) || matches(row->albedo) || matches(row->mr) || matches(row->normal)){
                    auto copy=std::make_shared<Record>(*row);
                    for(auto* path:{&copy->prefab.source,&copy->albedo,&copy->mr,&copy->normal})
                        if(matches(*path))*path=newPath.generic_string();
                    current=copy;
                }
            }
            row=current;
        }
        for(auto& node:parked){
            auto* model=node.second->GetComponent<ModelComponent>();
            if(model && matches(model->GetFilePath()))model->RelinkSource(newPath.generic_string());
        }
    }
    void Label(const char* label){hint=label;}
    bool Can(bool redo) const {return !contents.expired() && (redo?cursor+1<steps.size():cursor>0);}
    // Explicit, synchronous commands can call existing Commit-based helpers.
    // The outermost command owns the label and the only resulting revision.
    template<class Edit> void Group(const char* label,Edit edit){
        if(contents.expired())return;
        if(grouping){edit();return;}
        Commit();
        grouping=true;
        try{edit();}
        catch(...){
            grouping=false;
            Label(label);Commit(); // Keep any applied part undoable.
            throw;
        }
        grouping=false;
        Label(label);Commit();
    }
    void Observe(){
        if(ImGui::IsMouseDown(0) || ImGui::IsAnyItemActive()){pending=true;return;}
        const double now=ImGui::GetTime();
        if(!pending && hint.empty() && now<nextScan && !ImGui::IsMouseReleased(0) &&
            !ImGui::IsMouseReleased(1) && !ImGui::GetIO().KeyCtrl)return;
        pending=false;nextScan=now+0.25;
        Commit();
    }
    void Commit(){
        if(grouping || contents.expired())return;
        const Revision* old=steps.empty()?nullptr:&steps[cursor];
        Revision next;
        next.lights=scene->GetLighting();next.shadows=scene->AreShadowsEnabled();
        const auto& objects=scene->GetObjects();
        next.rows.reserve(objects.size());
        
        bool changed=!old || old->rows.size()!=objects.size() || old->shadows!=next.shadows ||
            std::memcmp(&next.lights,&old->lights,sizeof(next.lights))!=0;
        std::string action=!old?"Scene opened":old->rows.size()<objects.size()?"Create":
            old->rows.size()>objects.size()?"Delete":"Lighting";
        // Preserve shared rows when deletion or reordering shifts the remaining objects.
        std::unordered_map<Id,Entry> byId;
        for(auto* obj:objects){
            const auto index=next.rows.size();
            auto prev=old && index<old->rows.size()?old->rows[index]:Entry{};
            if(old && (!prev || prev->id!=obj->ObjectId())){
                if(byId.empty() && !old->rows.empty()){
                    byId.reserve(old->rows.size());
                    for(auto& e:old->rows)byId.emplace(e->id,e);
                }
                auto match=byId.find(obj->ObjectId());
                prev=match==byId.end()?Entry{}:match->second;
                if(prev)changed=true;
            }
            Record state(obj);
            if(prev && state.Same(*prev)){next.rows.push_back(prev);continue;}
            if(old && action=="Lighting"){
                action=prev && prev->parent!=state.parent?"Reparent":prev && prev->name!=state.name?"Rename":"Edit";
                action+="  "+state.name;
            }
            changed=true;
            next.rows.emplace_back(std::make_shared<Record>(std::move(state)));
        }
        if(!changed){
            hint.clear();
            // A group may create and delete the same object without a revision.
            if(parkedSinceTrim)Trim();
            return;
        }
        next.label=hint.empty()?action:hint;hint.clear();
        next.number=++sequence;
        DiscardRedo();
        steps.push_back(std::move(next));cursor=steps.size()-1;Trim();
    }
    // Only selected roots change parent. Descendants follow without a second transform.
    bool Attach(const std::vector<GameObject*>& selection,GameObject* target,bool before=false){
        if(!LiveSelection(selection,target) || (before && !target))return false;
        auto& live=scene->m_pGameObjects;
        std::unordered_set<GameObject*> selected(selection.begin(),selection.end());
        auto* parent=before?target->Parent():target;
        if(target && (target->GetParentScene()!=scene || target->locked || selected.count(target)))return false;
        for(auto* a=parent;a;a=a->Parent())if(selected.count(a))return false;
        std::vector<GameObject*> roots,parents;
        std::vector<Record> previous;
        for(auto* o:live)if(selected.count(o)){
            if(o->locked)return false;
            auto* p=o->Parent();
            while(p && !selected.count(p))p=p->Parent();
            if(!p){roots.push_back(o);parents.push_back(o->Parent());previous.emplace_back(o);}
        }
        if(roots.empty())return false;
        Commit();
        auto rollback=[&](){
            for(size_t i=0;i<roots.size();i++){
                roots[i]->Reparent(parents[i],false);
                previous[i].Apply(roots[i]);
            }
            return false;
        };
        for(auto* obj:roots){
            if(!obj->Reparent(parent))return rollback();
            if(before && !parent)obj->folder=target->folder;
        }
        for(auto* item:live){
            unsigned depth=0;
            for(auto* a=item->Parent();a;a=a->Parent())if(++depth>128)return rollback();
        }
        if(before){
            std::unordered_set<GameObject*> moving(roots.begin(),roots.end());
            live.erase(std::remove_if(live.begin(),live.end(),[&](GameObject* o){return moving.count(o)!=0;}),live.end());
            live.insert(std::find(live.begin(),live.end(),target),roots.begin(),roots.end());
        }
        Label(before?"Reorder":parent?"Attach":"Detach");Commit();return true;
    }
    bool Erase(const std::vector<GameObject*>& roots){
        if(!LiveSelection(roots))return false;
        Commit();
        std::unordered_set<GameObject*> selected(roots.begin(),roots.end()),group;
        for(auto* obj:scene->GetObjects()){
            for(auto* p=obj;p;p=p->Parent())if(selected.count(p)){
                if(obj==scene->GetSceneCamera() || obj->locked){message="A locked object or the active camera cannot be deleted.";show=true;return false;}
                group.insert(obj);break;
            }
        }
        if(group.empty())return false;
        auto& live=scene->m_pGameObjects;
        live.erase(std::remove_if(live.begin(),live.end(),[&](GameObject* obj){
            if(!group.count(obj))return false;
            Park(obj);return true;
        }),live.end());
        hint="Delete "+std::to_string(group.size())+" object(s)";Commit();return true;
    }
    bool Jump(size_t index){
        if(grouping || contents.expired() || index>=steps.size() || index==cursor)return false;
        auto& target=steps[index];
        std::unordered_map<Id,GameObject*> all;
        for(auto* obj:scene->GetObjects()){
            if(obj->GetToBeRemoved() || !all.emplace(obj->ObjectId(),obj).second){
                message="Scene objects changed outside history. Finish removal or reopen the scene.";return false;
            }
        }
        for(auto& pair:parked)if(!all.emplace(pair.first,pair.second.get()).second){
            message="A restored object ID would collide with a live object.";return false;
        }
        std::unordered_set<Id> keep;
        std::vector<GameObject*> result;
        for(auto& row:target.rows){
            if(!all.count(row->id)){message="Object removed outside history. Reopen the scene to reset.";return false;}
            keep.insert(row->id);result.push_back(all.at(row->id));
        }
        for(auto& row:target.rows)if(row->parent && !keep.count(row->parent))return false;
        // Restore maps first so a missing file cannot leave half a branch attached.
        std::vector<Record> rollback;
        for(auto& row:target.rows){
            auto* obj=all.at(row->id);
            auto* m=Record::Surface(obj);
            if(!m)continue;
            const auto& s=m->GetSurface();
            if(s.baseColor==row->albedo && s.metallicRoughness==row->mr && s.normal==row->normal)continue;
            rollback.emplace_back(obj);
            if(!row->Maps(obj)){
                for(auto& prior:rollback)prior.Maps(all.at(prior.id));
                message="Restore the missing texture before replaying this edit.";return false;
            }
        }
        for(auto* obj:scene->GetObjects())if(!keep.count(obj->ObjectId()))Park(obj);
        for(auto* obj:result){
            auto it=parked.find(obj->ObjectId());
            if(it!=parked.end()){
                obj->m_lifetime=std::make_shared<int>(0);
                it->second.release();parked.erase(it);
            }
            obj->Reparent(nullptr,false);
        }
        scene->m_pGameObjects.swap(result);
        for(auto& row:target.rows){
            auto* obj=all.at(row->id);
            row->Apply(obj);
            if(row->parent)obj->Reparent(all.at(row->parent),false);
        }
        scene->SetLighting(target.lights);scene->EnableShadows(target.shadows);
        cursor=index;message.clear();hint.clear();UpdateIsolation();return true;
    }
    void Restore(bool redo){
        Commit();
        if(Can(redo))Jump(redo?cursor+1:cursor-1);
    }
    void Draw(){
        if(!show || contents.expired())return;
        ImGui::SetNextWindowSize({355,340},ImGuiCond_FirstUseEver);
        if(ImGui::Begin("History",&show)){
            for(int i=0;i<2;++i){
                if(i)ImGui::SameLine();
                ImGui::BeginDisabled(!Can(i!=0));
                if(ImGui::Button(i?"Redo":"Undo"))Restore(i!=0);
                ImGui::EndDisabled();
            }
            ImGui::SameLine();
            ImGui::TextDisabled("%d undo / %d redo",int(cursor),int(steps.size()-cursor-1));
            if(ImGui::SliderInt("Edit limit",&limit,4,256,"%d",ImGuiSliderFlags_AlwaysClamp))Trim();
            if(!message.empty())ImGui::TextWrapped("%s",message.c_str());
            for(size_t i=0;i<steps.size();++i){
                ImGui::PushID(int(i));
                auto label=std::to_string(steps[i].number)+"   "+steps[i].label+(steps[i].number==saved && external==savedExternal?"   [saved]":"");
                if(ImGui::Selectable(label.c_str(),i==cursor))Jump(i);
                ImGui::PopID();
            }
        }
        ImGui::End();
    }
};
