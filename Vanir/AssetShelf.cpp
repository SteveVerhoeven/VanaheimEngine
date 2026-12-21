#include "VanirPCH.h"
#include "PrefabPanel.h"
#include "AssetShelf.h"
#include "ObjectBrush.h"
#include "ControlHelp.h"
#include "PrefabAsset.h"
#include "SnapTarget.h"
#include <AssetLinks.h>
#include "EditorHistory.h"
#include "EditorSession.h"
#include <filesystem>
#include "StaticAsset.h"
#include "MeshPreview.h"
#include <Mesh.h>
#include <Graphics.h>
#include "Texture.h"
#include "Material_Basic.h"
#include <iomanip>
#include "Scene.h"
#include "Vanir.h"
#include <future>
#include <fstream>
#include <algorithm>

namespace Shelf
{
namespace fs=std::filesystem;
struct Instance
{
    fs::path path;
    std::vector<fs::path> files;
    std::vector<fs::file_time_type> times;
    std::vector<GameObject*> objects;
    std::vector<std::weak_ptr<int>> lives;
    std::weak_ptr<int> scene;
    DirectX::XMFLOAT3 origin{};
    bool Valid() const
    {
        return !scene.expired() && std::none_of(lives.begin(),lives.end(),[](auto& id){return id.expired();});
    }
};
static std::vector<Instance> instances;
static std::future<Assets::Package> pending;
static Instance request;
static std::string status="Drop a mesh or prefab onto Viewport";
static bool watch=true;

static void Start(Instance entry)
{
    if(pending.valid()) { status="Import busy. Drop again when ready."; return; }
    request=std::move(entry);
    status="Reading "+request.path.filename().string();
    pending=std::async(std::launch::async,[path=request.path]{return Assets::Decode(path);});
}

DirectX::XMFLOAT3 Placement(float u,float v)
{
    auto* active=Locator::GetSceneManagerService()->GetActiveGameScene();
    auto* t=active->GetSceneCamera()->GetComponent<TransformComponent>();
    const auto a=t->GetPosition(), d=t->GetForward();
    DirectX::XMFLOAT3 origin{a.x+d.x*6,a.y+d.y*6,a.z+d.z*6};
    if(u>=0 && u<=1 && v>=0 && v<=1){
        using namespace DirectX;
        auto* camera=Locator::GetSceneCameraService();
        XMVECTOR start,ray;
        SnapTarget::Ray(*camera,a,u,v,start,ray);
        auto* hit=Locator::GetGraphicsService()->Pick(u,v);
        auto* model=hit?hit->GetComponent<ModelComponent>():nullptr;
        if(model && model->GetMesh() && model->GetMesh()->SurfaceHit(hit->GetComponent<TransformComponent>()->WorldNow(),
            start,ray,ImGui::GetIO().KeyCtrl,origin)){
            return origin;
        }
        const float y=XMVectorGetY(ray);
        float distance=std::abs(y)>.0001f?-XMVectorGetY(start)/y:6.f;
        if(!(distance>.25f && distance<200.f))distance=6.f;
        XMStoreFloat3(&origin,XMVectorAdd(start,XMVectorScale(ray,distance)));
    }
    return origin;
}

static fs::path brushAsset;
static ObjectBrush::Settings brush;
static bool brushOpen=false;
static std::string brushMessage;
static std::weak_ptr<int> brushScene;

void PickBrush(const fs::path& path){
    brushAsset=path;
    brushScene=Locator::GetSceneManagerService()->GetActiveGameScene()->Contents();
    brushOpen=true;
    brushMessage.clear();
}

void BrushPanel(){
    if(!brushOpen)return;
    if(brushScene.expired() || brushScene.lock()!=Locator::GetSceneManagerService()->GetActiveGameScene()->Contents().lock()){
        brushOpen=false;return;
    }
    if(!ImGui::GetIO().WantTextInput && ImGui::IsKeyPressed(ImGuiKey_Escape,false)){
        brushOpen=false;return;
    }
    ImGui::SetNextWindowSize({310,318},ImGuiCond_FirstUseEver);
    if(ControlHelp::Smoke()){
        const auto pos=ImGui::GetMainViewport()->Pos;
        ImGui::SetNextWindowPos({pos.x+ImGui::GetMainViewport()->Size.x-320,pos.y+80});
    }
    if(ImGui::Begin("Object painting",&brushOpen,ImGuiWindowFlags_NoSavedSettings)){
        ImGui::TextWrapped("%s",brushAsset.filename().string().c_str());
        ImGui::Separator();
        ImGui::InputInt("Seed",&brush.seed);
        ImGui::SliderInt("Density",&brush.density,1,32,"%d / click",ImGuiSliderFlags_AlwaysClamp);
        ImGui::SliderFloat("Radius",&brush.radius,.05f,25.f,"%.2f m",ImGuiSliderFlags_AlwaysClamp);
        ImGui::SliderFloat("Yaw range",&brush.yaw,0.f,180.f,"+/- %.0f deg",ImGuiSliderFlags_AlwaysClamp);
        ImGui::SliderFloat("Min scale",&brush.low,.05f,5.f,"%.2fx",ImGuiSliderFlags_AlwaysClamp);
        brush.high=(std::max)(brush.low,brush.high);
        ImGui::SliderFloat("Max scale",&brush.high,brush.low,5.f,"%.2fx",ImGuiSliderFlags_AlwaysClamp);
        ImGui::TextWrapped("Click the scene to stamp at the hit height. Ctrl+Z undoes one stamp. Esc exits.");
        if(!brushMessage.empty())ImGui::TextWrapped("%s",brushMessage.c_str());
        if(ImGui::Button("Finish painting"))brushOpen=false;
    }
    ImGui::End();
}

static void Stamp(Scene& scene,EditorHistory& edits,DirectX::XMFLOAT3 center){
    const auto pattern=ObjectBrush::Pattern(brush);
    const auto package=Assets::Decode(brushAsset);
    // Each painted part owns an editable mesh and is embedded in the scene.
    // Bound a single upload even for large or multi-part imports.
    size_t bytes=0;
    for(const auto& part:package.parts){
        const auto cost=part.vertices.size()*sizeof(Vertex_Input)+part.indices.size()*sizeof(uint32_t);
        if(cost>32*1024*1024/pattern.size()-bytes)
            throw std::runtime_error("Reduce density or use a smaller asset (32 MiB per stamp).");
        bytes+=cost;
    }
    if(package.parts.empty() || package.parts.size()>128/pattern.size())
        throw std::runtime_error("Choose a mesh with fewer parts or reduce density.");
    std::vector<GameObject*> added;
    added.reserve(pattern.size()*package.parts.size());
    edits.Bind(&scene);
    edits.Group("Paint objects",[&]{
        try{
            for(auto sample:pattern)for(const auto& part:package.parts){
                auto* obj=Assets::Place(scene,part,{center.x+sample.x,center.y,center.z+sample.z});
                if(!obj)throw std::runtime_error("Paint cancelled. Mesh upload failed.");
                added.push_back(obj);
                auto* transform=obj->GetComponent<TransformComponent>();
                transform->Rotate(0,sample.yaw,0);
                transform->Scale(sample.scale,sample.scale,sample.scale);
            }
        }catch(...){
            for(auto* obj:added)scene.RemoveGameObject(obj);
            throw;
        }
    });
    edits.ClearIsolation();
    brushMessage="Painted "+std::to_string(pattern.size())+" copies.";
}

bool BrushViewport(ImVec2 origin,ImVec2 size,bool hovered){
    if(!brushOpen || brushScene.expired())return false;
    auto* scene=Locator::GetSceneManagerService()->GetActiveGameScene();
    if(brushScene.lock()!=scene->Contents().lock())return false;
    if(!hovered || ImGui::GetIO().KeyAlt || ImGui::IsMouseDown(1) || ImGui::GetDragDropPayload())return true;
    const auto mouse=ImGui::GetMousePos();
    const auto center=Placement((mouse.x-origin.x)/size.x,(mouse.y-origin.y)/size.y);
    using namespace DirectX;
    const auto vp=XMLoadFloat4x4(&Locator::GetSceneCameraService()->GetViewProjection());
    auto* draw=ImGui::GetWindowDrawList();
    draw->PushClipRect(origin,{origin.x+size.x,origin.y+size.y},true);
    for(auto sample:ObjectBrush::Pattern(brush)){
        XMFLOAT4 q;
        XMStoreFloat4(&q,XMVector4Transform(XMVectorSet(center.x+sample.x,center.y,center.z+sample.z,1),vp));
        if(q.w<=.01f || q.z<0 || q.z>q.w)continue;
        ImVec2 p{origin.x+size.x*.5f*(1+q.x/q.w),origin.y+size.y*.5f*(1-q.y/q.w)};
        draw->AddCircleFilled(p,5.f,IM_COL32(15,27,42,220));
        draw->AddCircleFilled(p,3.f,IM_COL32(89,239,191,255));
    }
    draw->PopClipRect();
    if(ImGui::IsMouseClicked(0)){
        try{Stamp(*scene,Locator::GetEditorService()->GetUI<InspectorUI>()->History(),center);}
        catch(const std::exception& e){brushMessage=e.what();}
    }
    return true;
}

ImVec2 smokeSource{},smokeTarget{};
void BrushInput(int next){
    if(next<143 || next>153 || !GetEnvironmentVariableA("GITHUB_ACTIONS",nullptr,0))return;
    auto& io=ImGui::GetIO();
    auto p=next<=145?smokeSource:smokeTarget;
    if(next==145)p.x+=22;
    io.AddMousePosEvent(p.x,p.y);
    if(next==144 || next==147 || next==151 || next==152)
        io.AddMouseButtonEvent(0,next==144 || next==151);
}

void BrushSmoke(int frame) try {
    if(frame<140 || frame>156 || !GetEnvironmentVariableA("GITHUB_ACTIONS",nullptr,0))return;
    auto* scene=Locator::GetSceneManagerService()->GetActiveGameScene();
    auto* panel=Locator::GetEditorService()->GetUI<InspectorUI>();
    auto& history=panel->History();
    static size_t initial=0;
    static DirectX::XMFLOAT3 center{};
    auto count=[&]{return scene->GetObjects().size();};
    auto require=[](bool pass,const char* why){if(!pass)throw std::runtime_error(why);};
    if(frame==140){
        Locator::GetGraphicsService()->gameView=false;
        panel->SetHighlightedGameObject(nullptr);
        initial=count();
        ImGui::SetWindowFocus("Viewport");
    }
    if(frame==150){
        require(count()==initial+1 && !instances.empty() && instances.back().path.filename()=="Wedge.obj",
            "Wedge drag/drop did not reach scene");
        std::ofstream("smoke-qol08.txt",std::ios::app)<<"Viewport drag/drop passed\n";
        PickBrush("../Game/Assets/Workshop/Wedge.obj");
        brush={73,6,1.8f,135.f,.45f,.85f};
        history.Commit();
    }
    if(frame==152){
        require(count()==initial+7,"Expected six painted meshes");
        const auto pattern=ObjectBrush::Pattern(brush);
        const auto pos=scene->GetObjects().at(initial+1)->GetComponent<TransformComponent>()->GetPosition();
        center={pos.x-pattern[0].x,pos.y,pos.z-pattern[0].z};
    }
    if(frame==153){
        panel->Restore(false);
        require(count()==initial+1,"One undo must remove exactly the brush stamp");
    }
    if(frame==154){
        panel->Restore(true);
        require(count()==initial+7,"Redo did not restore stamp");
    }
    if(frame==155 && count()==initial+7){
        SceneSerializer serializer;
        // Deserialize adopts the new scene resources. Reload into the active
        // disposable document so no live object points at the previous meshes.
        Scene& reopened=*scene;
        const std::string path="smoke-paint.Vanaheim";
        panel->SetHighlightedGameObject(nullptr);
        require(serializer.Serialize(path,scene) && serializer.Deserialize(path,scene,panel),"Paint scene reload");
        history.Bind(scene);
        require(reopened.GetObjects().size()==initial+7,"Reloaded count");
        const auto pattern=ObjectBrush::Pattern(brush);
        for(size_t i=0;i<pattern.size();++i){
            auto* obj=reopened.GetObjects().at(initial+1+i);
            auto* t=obj->GetComponent<TransformComponent>();
            auto p=t->GetPosition();
            auto s=pattern[i];
            require(obj->GetComponent<ModelComponent>() && std::abs(p.x-center.x-s.x)<.001f &&
                std::abs(p.z-center.z-s.z)<.001f && std::abs(p.y-center.y)<.001f &&
                std::abs(t->GetLocalRotationRadians().y-DirectX::XMConvertToRadians(s.yaw))<.001f &&
                std::abs(t->GetScale().x-s.scale)<.001f,"Stored seeded transform");
        }
        PickBrush("../Game/Assets/Workshop/Wedge.obj");
        brushMessage="Verified 6 copies after scene reload.";
        std::ofstream("smoke-qol06.txt")<<"Seed, density, yaw, scale, undo, redo and reload passed\n";
    }
}catch(const std::exception& e){
    std::ofstream("smoke-errors.txt",std::ios::app)<<"Brush "<<frame<<" "<<e.what()<<" "<<status<<" "<<brushMessage<<std::endl;
}

void Drop(const fs::path& path,float u,float v)
{
    Instance entry;
    entry.path=path;
    entry.scene=Locator::GetSceneManagerService()->GetActiveGameScene()->Contents();
    entry.origin=Placement(u,v);
    if(path.extension()==".prefab" && PrefabAsset::IsHierarchy(path)){
        PrefabPanel::Place(path,entry.origin);
        return;
    }
    Start(std::move(entry));
}

static fs::file_time_type Stamp(const fs::path& file)
{
    std::error_code ec;
    return fs::last_write_time(file,ec);
}

bool References(const fs::path& path){
    if(brushOpen && AssetLinks::Key(path)==AssetLinks::Key(brushAsset))return true;
    if(pending.valid())return true; // Dependencies are still being decoded.
    const auto key=AssetLinks::Key(path);
    for(const auto& entry:instances){
        if(!entry.Valid())continue;
        if(AssetLinks::Key(entry.path)==key)return true;
        for(const auto& item:entry.files)if(AssetLinks::Key(item)==key)return true;
    }
    auto linked=[&](const Scene& scene){
        for(auto* obj:scene.GetObjects())if(!obj->prefab.source.empty() &&
            AssetLinks::Key(AssetLinks::Resolve(obj->prefab.source))==key)return true;
        return false;
    };
    if(linked(*Locator::GetSceneManagerService()->GetActiveGameScene()))return true;
    bool found=false;
    EditorSession::Get().VisitInactive([&](Scene& document,EditorHistory&){
        if(linked(document)){found=true;return;}
        for(auto* obj:document.GetObjects()){
            auto* model=obj->GetComponent<ModelComponent>();
            if(!model)continue;
            auto match=[&](const std::string& value){
                return !value.empty() && AssetLinks::Key(AssetLinks::Resolve(value))==key;
            };
            if(match(model->GetFilePath())){found=true;break;}
            auto* surface=dynamic_cast<Material_Basic*>(model->GetMaterial());
            if(!surface)continue;
            const auto& maps=surface->GetSurface();
            if(match(maps.baseColor) || match(maps.metallicRoughness) || match(maps.normal)){
                found=true;
                break;
            }
        }
    });
    return found;
}

bool MoveAsset(AssetCatalog& catalog,const fs::path& path,const fs::path& destination)
{
    if(pending.valid() || !catalog.Move(path,destination))return false;
    auto old=AssetLinks::Key(path);
    auto update=[&](fs::path& value){if(AssetLinks::Key(value)==old)value=destination;};
    if(brushOpen)update(brushAsset);
    for(auto& entry:instances){
        update(entry.path);
        for(size_t i=0;i<entry.files.size();i++){
            update(entry.files[i]);entry.times[i]=Stamp(entry.files[i]);
        }
    }
    auto relink=[&](Scene& document,EditorHistory& edits){
        for(auto* obj:document.GetObjects()){
            if(!obj->prefab.source.empty() && AssetLinks::Key(obj->prefab.source)==old)
                obj->prefab.source=destination.generic_string();
            auto* model=obj->GetComponent<ModelComponent>();
            if(model && !model->GetFilePath().empty() && AssetLinks::Key(model->GetFilePath())==old)
                model->RelinkSource(destination.generic_string());
            auto* surface=model?dynamic_cast<Material_Basic*>(model->GetMaterial()):nullptr;
            if(!surface)continue;
            auto s=surface->GetSurface();
            bool changed=false;
            for(auto* slot:{&s.baseColor,&s.metallicRoughness,&s.normal})if(!slot->empty() && AssetLinks::Key(*slot)==old){
                *slot=destination.generic_string();changed=true;
            }
            if(changed)surface->LoadPBRTextures(s.baseColor,s.metallicRoughness,s.normal);
        }
        edits.Relink(path,destination);
    };
    relink(*Locator::GetSceneManagerService()->GetActiveGameScene(),
           Locator::GetEditorService()->GetUI<InspectorUI>()->History());
    EditorSession::Get().VisitInactive(relink);
    return true;
}

void Tick(Scene& scene)
{
    if(pending.valid())
    {
        if(pending.wait_for(std::chrono::seconds(0))!=std::future_status::ready) return;
        try
        {
            auto package=pending.get();
            if(!request.Valid() || request.scene.lock()!=scene.Contents().lock()) { status="Import cancelled: scene or selection removed"; return; }
            const bool reload=!request.objects.empty();
            if(reload && package.parts.size()!=request.objects.size()) throw std::runtime_error("Part count changed. Drop again.");
            for(size_t i=0;i<package.parts.size();++i)
            {
                if(reload)
                {
                    if(!Assets::Replace(*request.objects[i],package.parts[i])) throw std::runtime_error("Could not replace mesh");
                    Locator::GetEditorService()->GetUI<InspectorUI>()->History().MarkExternal();
                }
                else
                {
                    auto* object=Assets::Place(scene,package.parts[i],request.origin);
                    if(!object)
                    {
                        for(auto* placed:request.objects) scene.RemoveGameObject(placed);
                        throw std::runtime_error("Could not create mesh or texture");
                    }
                    request.objects.push_back(object);
                    request.lives.push_back(object->Lifetime());
                }
            }
            request.files=std::move(package.dependencies);
            request.times.clear();
            for(auto& file:request.files) request.times.push_back(Stamp(file));
            if(!reload) Locator::GetEditorService()->GetUI<InspectorUI>()->SetHighlightedGameObject(request.objects.front());
            status=(reload?"Reloaded ":"Placed ")+request.path.filename().string();
            if(reload)
            {
                for(auto& item:instances) if(item.objects==request.objects) item=request;
            }
            else instances.push_back(request);
        }
        catch(const std::exception& e){status=e.what();}
    }
    static auto next=std::chrono::steady_clock::now();
    if(std::chrono::steady_clock::now()<next) return;
    next=std::chrono::steady_clock::now()+std::chrono::seconds(1);
    instances.erase(std::remove_if(instances.begin(),instances.end(),[](auto& i){return !i.Valid();}),instances.end());
    if(watch) for(auto& entry:instances)if(entry.scene.lock()==scene.Contents().lock())
        for(size_t i=0;i<entry.files.size();++i)
        {
            auto time=Stamp(entry.files[i]);
            if(time!=entry.times[i]) { entry.times[i]=time; Start(entry); return; }
        }
}

static void WritePrefab(const Instance& entry)
{
    if(!entry.Valid() || entry.objects.size()!=1 || entry.path.extension()==".prefab") return;
    auto* model=entry.objects[0]->GetComponent<ModelComponent>();
    auto* surface=model?dynamic_cast<Material_Basic*>(model->GetMaterial()):nullptr;
    if(!surface) return;
    const auto& s=surface->GetSurface();
    std::ostringstream data;
    data<<"source: "<<std::quoted(entry.path.filename().string())<<"\nroughness: "<<s.roughness
        <<"\nmetallic: "<<s.metallic<<"\nweathering: "<<s.weathering<<"\nemission: "<<s.emission
        <<"\nopacity: "<<s.opacity<<"\n";
    try{
        AssetLinks::Index index;
        index.Load();
        const auto id=index.Token(entry.path);
        if(!id.empty())data<<"sourceId: "<<std::quoted(id)<<"\n";
    }catch(const std::exception&){status="Check the project asset index before saving.";return;}
    auto out=entry.path;
    out.replace_extension(".prefab");
    HANDLE file=CreateFileW(out.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(file==INVALID_HANDLE_VALUE){status="Cannot create prefab. Check name and permissions.";return;}
    std::string bytes=data.str();
    DWORD written=0;
    bool ok=WriteFile(file,bytes.data(),static_cast<DWORD>(bytes.size()),&written,nullptr) && written==bytes.size();
    CloseHandle(file);
    if(!ok) DeleteFileW(out.c_str());
    status=ok?"Prefab saved. Refresh Content Browser.":"Could not save prefab";
}

void Draw()
{
    ImGui::TextWrapped("%s",status.c_str());
    ImGui::Checkbox("Watch source files",&watch);
    if(ImGui::Button("Place sample marker")) Drop("../Game/Assets/Workshop/Marker.prefab");
    int id=0;
    for(auto& entry:instances)
    {
        if(entry.scene.lock()!=Locator::GetSceneManagerService()->GetActiveGameScene()->Contents().lock())continue;
        ImGui::PushID(++id);
        if(ImGui::SmallButton("Reload")) Start(entry);
        ImGui::SameLine();
        if(ImGui::TreeNode("##source","%s",entry.path.filename().string().c_str()))
        {
            if(entry.objects.size()==1 && entry.path.extension()!=".prefab" && ImGui::Button("Save surface prefab"))
                WritePrefab(entry);
            for(auto& file:entry.files) ImGui::TextWrapped("%s",file.generic_string().c_str());
            ImGui::TreePop();
        }
        ImGui::PopID();
    }
}

// Exercise identity and material loading in the disposable CI package only.
static void CheckAssetIdentity(const fs::path& texture){
    auto require=[](bool pass,const char* message){if(!pass)throw std::runtime_error(message);};
    struct IsolatedResources {
        ResourceManager* original=Locator::GetResourceManagerService();
        ResourceManager assets;
        IsolatedResources(){Locator::ProvideResourceService(&assets);}
        ~IsolatedResources(){Locator::ProvideResourceService(original);}
    } isolated;
    const auto root=fs::path("../Game/Assets")/("Identity-"+std::to_string(GetCurrentProcessId()));
    require(fs::create_directory(root),"Asset test directory");
    fs::create_directory(root/"Other");
    const auto source=root/"Shared.bmp",moved=root/"Other/Renamed.bmp";
    const auto other=root/"Other/Shared.bmp";
    const auto mesh=root/"Test.obj",nextMesh=root/"Other/New.obj";
    const auto prefab=root/"Rotor.prefab";
    fs::copy_file(texture,source);
    fs::copy_file(texture,other);
    fs::copy_file("../Game/Assets/Workshop/Wedge.obj",mesh);
    AssetCatalog catalog;
    catalog.Start(AssetLinks::IndexFile(),true);
    catalog.Discover();
    AssetLinks::Index before;
    before.Load();
    const auto token=before.Token(source);
    require(!token.empty() && token!=before.Token(other) && !before.Token(mesh).empty(),"Distinct asset identities");
    std::ofstream(prefab)<<"source: Test.obj\nsourceId: "<<std::quoted(before.Token(mesh))<<"\n";
    auto part=Assets::Decode(prefab).parts.at(0);
    part.base=source.generic_string();
    Scene scene;
    require(Assets::Place(scene,part,{0,0,0})!=nullptr,"Create referenced object");
    SceneSerializer serializer;
    const auto first=root/"First.Vanaheim",second=root/"Second.Vanaheim";
    require(serializer.Serialize(first.string(),&scene) && serializer.Serialize(second.string(),&scene),"Write two scenes");
    require(catalog.Move(source,moved) && catalog.Move(mesh,nextMesh),"Move referenced source and map");
    // A different file at each old path must not hijack an identity.
    std::ofstream(source)<<"replacement";
    std::ofstream(mesh)<<"replacement";
    catalog.Discover();
    AssetLinks::Index reopened;
    reopened.Load();
    require(token==reopened.Token(moved) && token!=reopened.Token(source),"ID after path reuse");
    require(Assets::Decode(prefab).parts.size()==1,"Reopen moved prefab source");
    for(const auto& saved:{first,second}){
        require(serializer.Deserialize(saved.string(),&scene,nullptr),"Reopen referenced scene");
        auto* model=scene.GetObjects().at(0)->GetComponent<ModelComponent>();
        auto* material=dynamic_cast<Material_Basic*>(model->GetMaterial());
        require(material && fs::equivalent(material->GetSurface().baseColor,moved),"Material followed identity");
    }
    const auto refs=AssetCatalog::References(moved);
    require(std::count_if(refs.begin(),refs.end(),[](const auto& text){return text.find(" / BaseMap")!=std::string::npos;})==2,
        "Expected two typed asset references");
    const auto broken=root/"Broken.Vanaheim";
    std::ofstream(broken)<<"Scene: [incomplete";
    auto unknown=AssetCatalog::References(other);
    require(std::any_of(unknown.begin(),unknown.end(),[](const auto& text){return text.find("scan incomplete")!=std::string::npos;}),
        "Incomplete dependency scan must prevent trash");
    fs::remove(broken);
    fs::remove(moved);
    const auto original=scene.GetObjects().at(0);
    require(!serializer.Deserialize(first.string(),&scene,nullptr) && scene.GetObjects().at(0)==original,
        "Missing identity must keep active scene");
    require(catalog.RestoreMissing(AssetLinks::Key(moved).generic_string(),other) &&
        !catalog.RestoreMissing(AssetLinks::Key(moved).generic_string(),other) &&
        serializer.Deserialize(first.string(),&scene,nullptr),"Explicit relink without overwrite");
    require(before.Token(other)==reopened.Token(other),"Independent same-name texture");
    fs::remove_all(root);
    std::ofstream("smoke-asset-identity.txt")<<"Two scenes, reused paths, moved prefab, typed dependencies, incomplete scan and relink: pass"<<std::endl;
}

void Smoke(Scene& scene)
{
    try
    {
        const std::string sample="../Game/Assets/Textures/BenchmarkSteelBase.bmp";
        auto srgb=Texture::Acquire(sample,Texture::ColorSpace::SRGB);
        auto linear=Texture::Acquire(sample,Texture::ColorSpace::Linear);
        if(!srgb || !linear || srgb==linear || srgb!=Texture::Acquire(sample,Texture::ColorSpace::SRGB))
            throw std::runtime_error("PBR cache identity");
        const auto target=L"smoke-bake-"+std::to_wstring(GetTickCount64())+L".dds";
        if(FAILED(Texture::BakeDDS(L"../Game/Assets/Textures/BenchmarkSteelBase.bmp",target)))
            throw std::runtime_error("BC3 mip chain");
        DeleteFileW(target.c_str());
        if(GetEnvironmentVariableA("GITHUB_ACTIONS",nullptr,0)){
            fs::create_directories("Recovery");
            auto tmp=fs::path("../Game/Assets")/("preview-"+std::to_string(GetCurrentProcessId())+".bmp");
            auto dst=tmp.parent_path()/("moved-"+tmp.filename().string());
            const auto index="Recovery/fixture-"+std::to_string(GetCurrentProcessId())+".index";
            AssetCatalog catalog;
            catalog.Start(index,true);
            if(!fs::copy_file(sample,tmp))throw std::runtime_error("Asset fixture");
            auto id=catalog.Track(tmp);
            catalog.Tag(tmp,true,"Foundry");
            if(catalog.Move(tmp,dst,true) || !fs::exists(dst))throw std::runtime_error("Simulated move interruption");
            AssetCatalog recovered;
            recovered.Start(index,true);
            if(!fs::exists(tmp) || fs::exists(dst) || recovered.Track(tmp)!=id || !recovered.Star(tmp))
                throw std::runtime_error("Incomplete asset move recovery");
            if(!recovered.Move(tmp,dst) || !fs::equivalent(AssetLinks::Resolve(tmp.string()),dst) ||
               AssetLinks::Move(dst,sample))throw std::runtime_error("Asset move and redirect");

            AssetCatalog reopened;reopened.Start(index,true);
            if(!id || reopened.Track(dst)!=id || !reopened.Star(dst) || reopened.Collection(dst)!="Foundry")
                throw std::runtime_error("Asset index round trip");
            auto manifest=tmp;manifest.replace_extension(".prefab");
            if(fs::exists(manifest))throw std::runtime_error("Fixture conflict");
            std::ofstream(manifest)<<"source: "<<std::quoted(dst.filename().string());
            if(AssetCatalog::References(dst).empty())throw std::runtime_error("Asset reference scan");
            fs::remove(manifest);fs::remove(dst);fs::remove(index);
            CheckAssetIdentity(sample);
            std::ofstream("smoke-asset-move.txt")<<"Catalog ID, favorite, collection, reference scan, move and overwrite guard: pass"<<std::endl;
        }
        auto binary=std::async(std::launch::async,[]{return Assets::Decode("../Game/Assets/Workshop/Barrier.glb");});
        auto gltf=Assets::Decode("../Game/Assets/Workshop/Marker.prefab");
        auto obj=Assets::Decode("../Game/Assets/Workshop/Wedge.obj");
        if(gltf.parts.size()!=1 || obj.parts.size()!=1 || obj.parts.front().indices.size()!=24)
            throw std::runtime_error("Asset counts");
        auto barrier=binary.get();
        if(Preview::Build("../Game/Assets/Workshop/Barrier.glb").size()!=312)
            throw std::runtime_error("Mesh thumbnail");
        if(barrier.parts.size()!=1 || barrier.parts[0].indices.size()!=936 ||
           !Assets::Place(scene,barrier.parts[0],{-2.45f,0,-10.f}))
            throw std::runtime_error("GLB worker import");
        auto* placed=Assets::Place(scene,gltf.parts.front(),{1.95f,0,-13.f});
        if(!placed || !Assets::Replace(*placed,obj.parts.front()) || !Assets::Replace(*placed,gltf.parts.front()))
            throw std::runtime_error("GPU upload");
        std::ofstream("smoke-import.txt")<<"PBR cache, BC3 mip chain, async GLB, glTF prefab, OBJ, GPU replace: pass"<<std::endl;
    }
    catch(const std::exception& e){std::ofstream("smoke-errors.txt",std::ios::app)<<e.what()<<std::endl;}
}
}
