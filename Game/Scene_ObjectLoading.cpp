#include "GamePCH.h"
#include "Scene_ObjectLoading.h"

#include "Material_Basic.h"
#include "District.h"
#include "PhysicsBodyComponent.h"

Scene_ObjectLoading::Scene_ObjectLoading()
		   : Scene()
{}
Scene_ObjectLoading::~Scene_ObjectLoading()
{}

void Scene_ObjectLoading::Initialize()
{
    const District::Yard district;
    auto build = [this](const char* name, const District::Batch& batch, float roughness, float metallic, District::V pivot)
    {
        std::vector<Vertex_Input> vertices;
        vertices.reserve(batch.vertices.size());
        for(const auto& v : batch.vertices)
        {
            Vertex_Input vertex{};
            vertex.Position = {v.p.x-pivot.x,v.p.y-pivot.y,v.p.z-pivot.z};
            vertex.Color = {v.color.x,v.color.y,v.color.z};
            vertex.Normal = {v.n.x,v.n.y,v.n.z};
            vertex.UV = {v.u,v.v};
            vertices.push_back(vertex);
        }
        auto* mesh = new Mesh();
        mesh->Initialize(vertices,batch.indices);
        Locator::GetResourceManagerService()->Store3DMesh(mesh,name);
        auto* mat = new Material_Basic();
        mat->SetName(name);
        Create3DObject(name, {pivot.x,pivot.y,pivot.z}, mesh, mat);
        auto* surface = static_cast<Material_Basic*>(GetObjectByName(name)->GetComponent<ModelComponent>()->GetMaterial());
        const HRESULT hr = surface->SetSurfaceProperties(roughness,metallic);
        LOG_HRESULT(hr, "District surface", __FILE__, std::to_string(__LINE__));
        return surface;
    };
    build("Track",district.yard,.72f,.08f,{})->SetWeathering(.65f);
    build("Rail bed",district.ground,.9f,0,{})->SetWeathering(1.f);
    auto* ground=new PhysicsBodyComponent();
    auto& slab=ground->settings;
    slab.halfX=District::slabSize.x*.5f;
    slab.halfY=District::slabSize.y*.5f;
    slab.halfZ=District::slabSize.z*.5f;
    slab.offsetX=District::slabCenter.x;
    slab.offsetY=District::slabCenter.y;
    slab.offsetZ=District::slabCenter.z;
    GetObjectByName("Rail bed")->AddComponent(ground);
    for(const auto& part:district.items)
    {
        const bool steel=part.name.find("Freight ")==0;
        const bool train=part.name.find("Switch engine ")==0;
        const bool tree=part.name.find("Spruce ")==0;
        auto* surface=build(part.name.c_str(),part.mesh,steel?1.f:train?.53f:tree?.86f:.72f,
                            steel?1.f:train?.37f:tree?0.f:.08f,part.pivot);
        if(steel)
        {
            const HRESULT maps=surface->LoadPBRTextures("../Game/Assets/Textures/BenchmarkSteelBase.bmp",
                "../Game/Assets/Textures/BenchmarkSteelMR.bmp","../Game/Assets/Textures/BenchmarkSteelNormal.bmp");
            LOG_HRESULT(maps, "District textures", __FILE__, std::to_string(__LINE__));
        }
        else surface->SetWeathering(train?1.f:.65f);
    }

    LightingSettings light;
    for(int i=0;i<4;++i)
    {
        auto& lamp = light.lights[i];
        lamp.position[0]=-3.1f; lamp.position[1]=5.12f; lamp.position[2]=-11.f+12.f*float(i);
        lamp.intensity=165.f;
        lamp.coneCosine=.70f;
    }
    light.lights[4]={{6.7f,3.8f,4.6f},7,{1,.35f,.08f},32,{0,-1,0},-1};
    for(int i=0;i<2;++i)
        light.lights[i+5]={{i==0?-.88f:.88f,1.42f,5.52f},11,{1,.57f,.23f},55,{0,-.27f,-1},.9f};
    light.exposure = 1.03f;
    light.fogDensity = .006f;
    light.intensity = 1.25f;
    light.direction[0]=-.68f; light.direction[1]=.52f; light.direction[2]=-.35f;
    light.color[0]=1.f; light.color[1]=.73f; light.color[2]=.50f;
    light.ambient[0]=.064f; light.ambient[1]=.103f; light.ambient[2]=.187f;
    light.fogColor[0]=.215f; light.fogColor[1]=.257f; light.fogColor[2]=.354f;
    light.skyZenith[0]=.055f; light.skyZenith[1]=.105f; light.skyZenith[2]=.19f;
    light.shadowCenter[2]=12;
    SetLighting(light);
    EnableShadows(true);
    ActivateScene();
    Scene::Initialize();
    auto* transform = GetSceneCamera()->GetComponent<TransformComponent>();
    transform->Translate(-.5f, 2.6f, -21.0f);
    transform->Rotate(-4.f, 1.4f, 0.f);
}
void Scene_ObjectLoading::PostInitialize()
{ Scene::PostInitialize(); }
void Scene_ObjectLoading::Update(const float elapsedSec)
{ Scene::Update(elapsedSec); }
void Scene_ObjectLoading::FixedUpdate(const float timeEachUpdate)
{ Scene::FixedUpdate(timeEachUpdate); }
void Scene_ObjectLoading::LateUpdate()
{ Scene::LateUpdate(); }
void Scene_ObjectLoading::Render() const
{ Scene::Render(); }