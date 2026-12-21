#include "VanaheimPCH.h"
#include "Scene.h"
#include <unordered_set>
#include "SceneRenderer.h"
#include "LightComponent.h"
#include "ComponentRegistry.h"

#include "Material.h"
#include "Material_Basic.h"
#include "Graphics.h"
#include "ModelComponent.h"
#include "RenderComponent.h"
#include "Material_GPUInstance.h"

#include "Line.h"

//#include "MoveCameraCommand.h"
//#include "RotateCameraCommand.h"

#include "SceneCameraMovement.h"

Scene::Scene()
	  : m_Cleanup(false)
	  , m_IsActive(false)
	  , m_Name("Scene")
	  , m_pSceneCameraGO(nullptr)
	  , m_pGameObjects(std::vector<GameObject*>())
{ m_renderer = std::make_unique<SceneRenderer>(); }
Scene::~Scene()
{
	DELETE_POINTERS(m_pGameObjects, m_pGameObjects.size());
}

void Scene::Initialize()
{
	// Scene camera
	const std::string name{ "Camera-Main" };
	const DirectX::XMFLOAT3 pos{ 0, 50, -200 };
	CreateSceneCamera(name, pos);

	// Initialize objects
	for (GameObject* pObject : m_pGameObjects)
		pObject->Initialize();
}
void Scene::PostInitialize()
{
	m_pSceneCameraGO->PostInitialize();

	for (GameObject* pObject : m_pGameObjects)
		pObject->PostInitialize();
}
void Scene::Update(const float elapsedSec)
{
	if (!m_IsActive)
		return;

	m_pSceneCameraGO->Update(elapsedSec);

	for (GameObject* pObject : m_pGameObjects)
		pObject->Update(elapsedSec);

	Locator::GetResourceManagerService()->ResetInstancedMeshes();
}
void Scene::FixedUpdate(const float timeEachUpdate)
{
	if (!m_IsActive)
		return;

	m_pSceneCameraGO->FixedUpdate(timeEachUpdate);

	for (GameObject* pObject : m_pGameObjects)
		pObject->FixedUpdate(timeEachUpdate);
}
void Scene::LateUpdate()
{
	if (!m_IsActive)
		return;

	CleanScene();
}
LightingSettings Scene::ResolveLighting() const
{
    using namespace DirectX;
    auto frame=m_lighting;
    int slot=0;
    bool sun=false;
    for(auto* obj:m_pGameObjects){
        auto* light=obj->GetComponent<LightComponent>();
        if(!light || !light->data.enabled || obj->Hidden() || obj->GetToBeRemoved())continue;
        const auto& d=light->data;
        const auto world=obj->GetComponent<TransformComponent>()->WorldNow();
        if(XMVectorGetX(XMVector3LengthSq(world.r[2]))<1.e-10f)continue;
        XMFLOAT3 direction{},position{};
        XMStoreFloat3(&direction,XMVector3Normalize(world.r[2]));
        XMStoreFloat3(&position,world.r[3]);
        if(d.type==LightProperties::Directional){
            if(sun)continue;
            sun=true;
            frame.direction[0]=-direction.x;frame.direction[1]=-direction.y;frame.direction[2]=-direction.z;
            frame.color[0]=d.color.x;frame.color[1]=d.color.y;frame.color[2]=d.color.z;
            frame.intensity=d.power;
            continue;
        }
        while(slot<LightingSettings::Capacity && frame.lights[slot].intensity>0)++slot;
        if(slot>=LightingSettings::Capacity)continue;
        auto& lamp=frame.lights[slot++];
        lamp.position[0]=position.x;lamp.position[1]=position.y;lamp.position[2]=position.z;
        lamp.direction[0]=direction.x;lamp.direction[1]=direction.y;lamp.direction[2]=direction.z;
        lamp.color[0]=d.color.x;lamp.color[1]=d.color.y;lamp.color[2]=d.color.z;
        lamp.intensity=d.power;lamp.radius=d.radius;
        lamp.coneCosine=d.type==LightProperties::Spot?d.cone:-1.f;
    }
    return frame;
}
void Scene::PrepareRender()
{
    auto* graphics = Locator::GetGraphicsService();
    if (m_IsActive && graphics){
        m_frameLighting=ResolveLighting();
        m_renderer->Prepare(*graphics, m_pGameObjects, m_frameLighting, m_shadowsEnabled);
    }
}
void Scene::Render() const
{
    if (m_IsActive) m_renderer->Render(m_pGameObjects, m_frameLighting);
}
HRESULT Scene::GetEnvironmentStatus() const
{
    return m_renderer->GetEnvironmentStatus();
}

HRESULT Scene::GetShadowStatus() const
{
    return m_renderer->GetShadowStatus();
}
unsigned int Scene::Culled() const { return m_renderer->Culled(); }

unsigned Scene::ShadowCulled() const { return m_renderer->ShadowCulled(); }
void Scene::UseReferenceShadows(bool enabled) { m_renderer->UseReferenceShadows(enabled); }

unsigned int Scene::GetShadowDraws() const
{
    return m_renderer->GetShadowDraws();
}

static std::string AvailableName(const Scene& scene,const std::string& base)
{
    if(!scene.GetObjectByName(base))return base;
    std::unordered_set<std::string> used;
    for(auto* o:scene.GetObjects())used.insert(o->GetComponent<NameComponent>()->GetName());
    for(unsigned n=2;;++n){
        auto name=base+" "+std::to_string(n);
        if(!used.count(name))return name;
    }
}

void Scene::AddEmptyGameObject()
{
	GameObject* pGameObject{ new GameObject(AvailableName(*this,"Empty Game Object"))};
	AddGameObject(pGameObject);
}
void Scene::AddCamera()
{
	GameObject* pGameObject{ new GameObject(AvailableName(*this,"Camera"))};
	pGameObject->AddComponent(new CameraComponent());
	AddGameObject(pGameObject);
}
GameObject* Scene::AddLight(Components::Kind kind, const DirectX::XMFLOAT3& position)
{
    const char* name=nullptr;
    switch(kind){
    case Components::Kind::Point: name="Point light"; break;
    case Components::Kind::Spot: name="Spot light"; break;
    case Components::Kind::Sun: name="Directional light"; break;
    default: return nullptr;
    }
    auto object=std::make_unique<GameObject>(AvailableName(*this,name));
    auto* transform=object->GetComponent<TransformComponent>();
    transform->SetLocalPosition(position);
    if(kind!=Components::Kind::Point)transform->Rotate(45.f,0.f,0.f);
    if(!Components::Add(*object,kind))return nullptr;
    AddGameObject(object.get());
    return object.release();
}
void Scene::AddGameObject(GameObject* pGameObject)
{
	pGameObject->SetParentScene(this);

	// Find duplicates
	auto comp = pGameObject->GetComponent<LineComponent>();
	if (comp)
	{
		auto mesh = comp->GetMesh();
		if (mesh)
		{
			if (!Locator::GetResourceManagerService()->Load3DMesh(dynamic_cast<Mesh_Base*>(mesh), pGameObject))
			{
				DELETE_POINTER(pGameObject);
				return;
			}
		}
	}

	m_pGameObjects.push_back(pGameObject);
}
void Scene::RemoveGameObject(GameObject* pObject)
{
	if (!pObject || pObject == m_pSceneCameraGO) return;
	auto object = std::find(m_pGameObjects.begin(), m_pGameObjects.end(), pObject);
	if (object != m_pGameObjects.end())
	{
		auto distance{ std::distance(m_pGameObjects.begin(), object) };
		m_pGameObjects.erase(m_pGameObjects.begin() + distance);
        DELETE_POINTER(pObject);
	}
	
}
GameObject* Scene::GetObjectByName(const std::string& name) const
{
	for (GameObject* pGameObject : m_pGameObjects)
	{
		if (pGameObject)
			if (pGameObject->GetComponent<NameComponent>()->GetName() == name)
				return pGameObject;
	}
	return nullptr;
}

void Scene::CreateCamera(const std::string& name, const DirectX::XMFLOAT3& position, const bool isMainCamera)
{
	// Game Object
	GameObject* pMesh{ new GameObject(position, {}, {1,1,1}, name) };

	// Camera
	CameraComponent* pCameraComponent{ new CameraComponent() };
	pCameraComponent->SetIsMainCamera(isMainCamera);

	// Adding to game object
	pMesh->AddComponent(pCameraComponent);

	// Add to scene
	AddGameObject(pMesh);

	// Set as the main camera
	if (isMainCamera)
		SetSceneCamera(pMesh);

	// Edit game object in scene
	pMesh->GetComponent<TransformComponent>()->Translate(position);
}
void Scene::CreateSceneCamera(const std::string& name, const DirectX::XMFLOAT3& position)
{
	// Game Object
	m_navigationCamera.reset(new GameObject(position, {}, {1,1,1}, name));
    m_pSceneCameraGO = m_navigationCamera.get();
    m_pSceneCameraGO->SetParentScene(this);

	// Camera
	CameraComponent* pCameraComponent{ new CameraComponent() };
	pCameraComponent->SetIsMainCamera(true);

	// Camera movement
	SceneCameraMovement* pSceneCameraMovement{ new SceneCameraMovement() };

	// Adding to game object
	m_pSceneCameraGO->AddComponent(pCameraComponent);
	m_pSceneCameraGO->AddComponent(pSceneCameraMovement);

	// Edit game object in scene
	m_pSceneCameraGO->GetComponent<TransformComponent>()->Translate(position);
}
void Scene::Create3DObject(const std::string& name, const DirectX::XMFLOAT3& position, const std::string& meshPath, Material* pMaterial)
{
	// Game Object
	GameObject* pMeshGO{ new GameObject(position, {}, {1,1,1}, name) };

	// Model
	ModelComponent* pModelComponent{ new ModelComponent(meshPath) };
	pModelComponent->AddMaterial(pMaterial);

	// Adding to game object
	pMeshGO->AddComponent(pModelComponent);

	// Add to scene
	AddGameObject(pMeshGO);

	// Edit game object in scene
	pMeshGO->GetComponent<TransformComponent>()->Translate(position);
}
void Scene::Create3DObject(const std::string& name, const DirectX::XMFLOAT3& position, Mesh* pMesh, Material* pMaterial)
{
	// Game Object
	GameObject* pMeshGO{ new GameObject(position, {}, {1,1,1}, name) };

	// Model
	ModelComponent* pModelComponent{ new ModelComponent(pMesh) };
	pModelComponent->AddMaterial(pMaterial);

	// Adding to game object
	pMeshGO->AddComponent(pModelComponent);

	// Add to scene
	AddGameObject(pMeshGO);

	// Edit game object in scene
	pMeshGO->GetComponent<TransformComponent>()->Translate(position);
}
void Scene::CreateLineObject(const std::string& name, const DirectX::XMFLOAT3& position, Line* pLine)
{
	// Game Object
	GameObject* pLineGO{ new GameObject(position, {}, {1,1,1}, name) };

	// Model
	LineComponent* pLineComponent{ new LineComponent(pLine) };
	pLineComponent->AddMaterial(new Material_GPUInstance());

	// Adding to game object
	pLineGO->AddComponent(pLineComponent);
	
	// Edit game object in scene
	pLineGO->GetComponent<TransformComponent>()->Translate(position);

	// Add to scene
	AddGameObject(pLineGO);
}

void Scene::CleanScene()
{
	if (m_Cleanup == true)
	{
		for (auto it = m_pGameObjects.begin(); it != m_pGameObjects.end(); )
		{
			GameObject* pObject = *it;
			if (pObject != m_pSceneCameraGO && pObject->GetToBeRemoved())
			{
				it = m_pGameObjects.erase(it);
				DELETE_POINTER(pObject);
			}
			else ++it;
		}

		m_Cleanup = false;
	}
}