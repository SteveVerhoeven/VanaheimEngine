#include "VanaheimPCH.h"
#include "Scene.h"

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
{}
Scene::~Scene()
{
	if (m_shadowDepth) m_shadowDepth->Release();
	if (m_shadowView) m_shadowView->Release();
	DELETE_POINTERS(m_pGameObjects, m_pGameObjects.size());
	if (Locator::GetInputManagerService()->GetQuitGame())
		DELETE_POINTER(m_pSceneCameraGO);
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
void Scene::Render() const
{
	if (!m_IsActive)
		return;

	constexpr UINT resolution = 2048;
	DirectX::XMFLOAT4X4 lightMatrix{};
	auto* graphics = Locator::GetGraphicsService();
	m_shadowStatus = S_FALSE;
	if (m_shadowsEnabled && graphics && graphics->GetDeviceContext())
	{
		m_shadowStatus = S_OK;
		if (!m_shadowDepth || !m_shadowView)
			m_shadowStatus = graphics->CreateShadowDepthResources(resolution, &m_shadowDepth, &m_shadowView);
		if (SUCCEEDED(m_shadowStatus))
			m_shadowStatus = Graphics::BuildShadowProjection({m_lighting.shadowCenter[0],m_lighting.shadowCenter[1],m_lighting.shadowCenter[2]}, {m_lighting.direction[0],m_lighting.direction[1],m_lighting.direction[2]}, m_lighting.shadowRadius, lightMatrix);
		if (SUCCEEDED(m_shadowStatus))
		{
			Graphics::ShadowPass pass(graphics->GetDeviceContext(), m_shadowDepth, resolution);
			m_shadowStatus = pass.IsActive() ? RenderShadowCasters(m_shadowView, lightMatrix, resolution) : E_FAIL;
		}
	}
	for (auto* object : m_pGameObjects)
	{
		if (!object || object->GetToBeRemoved()) continue;
		auto* model = object->GetComponent<ModelComponent>();
		auto* material = model ? dynamic_cast<Material_Basic*>(model->GetMaterial()) : nullptr;
		if (material)
		{
			const auto& l = m_lighting;
			material->SetLighting({l.direction[0],l.direction[1],l.direction[2]},
				{l.color[0],l.color[1],l.color[2]}, l.intensity, {l.ambient[0],l.ambient[1],l.ambient[2]});
			material->SetAtmosphere(l.exposure, l.fogDensity, {l.fogColor[0],l.fogColor[1],l.fogColor[2]});
			material->SetShadowMap(m_shadowStatus == S_OK ? m_shadowView : nullptr, lightMatrix, resolution);
		}
		object->Render();
	}
}

HRESULT Scene::RenderShadowCasters(ID3D11ShaderResourceView* shadowMap, const DirectX::XMFLOAT4X4& lightMatrix, UINT resolution) const
{
	if (!m_IsActive) return S_FALSE;
	if (!shadowMap || !resolution) return E_INVALIDARG;
	auto* graphics = Locator::GetGraphicsService();
	if (!graphics || !graphics->GetDeviceContext()) return E_UNEXPECTED;
	for (auto* object : m_pGameObjects)
	{
		if (!object || object->GetToBeRemoved()) continue;
		auto* model = object->GetComponent<ModelComponent>();
		auto* renderer = object->GetComponent<RenderComponent>();
		if (!model || !renderer || !model->GetMesh()) continue;
		auto* material = dynamic_cast<Material_Basic*>(model->GetMaterial());
		if (!material) continue;
		material->Update(object);
		// Configure light matrix without binding the depth texture as an SRV during the write pass.
		auto* effect = material->GetEffect();
		if (!effect || !effect->IsValid()) return E_UNEXPECTED;
		auto* matrix = effect->GetVariableByName("gLightViewProjection")->AsMatrix();
		if (!matrix->IsValid()) return E_FAIL;
		float values[16];
		for (UINT row=0; row<4; ++row)
			for (UINT col=0; col<4; ++col) values[row*4+col] = lightMatrix.m[row][col];
		HRESULT hr = matrix->SetMatrix(values);
		if (FAILED(hr)) return hr;
		hr = renderer->RenderShadowMesh(graphics->GetDeviceContext(), model->GetMesh(), material);
		if (FAILED(hr)) return hr;
	}
	return S_OK;
}

void Scene::AddEmptyGameObject()
{
	GameObject* pGameObject{ new GameObject("Empty Game Object")};
	AddGameObject(pGameObject);
}
void Scene::AddCamera()
{
	GameObject* pGameObject{ new GameObject("Camera")};
	pGameObject->AddComponent(new CameraComponent());
	AddGameObject(pGameObject);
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
	auto object = std::find(m_pGameObjects.begin(), m_pGameObjects.end(), pObject);
	if (object != m_pGameObjects.end())
	{
		auto distance{ std::distance(m_pGameObjects.begin(), object) };
		m_pGameObjects.erase(m_pGameObjects.begin() + distance);
	}
	
	DELETE_POINTER(pObject);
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
	m_pSceneCameraGO = new GameObject(position, {}, {1,1,1}, name);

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
			if (pObject->GetToBeRemoved())
			{
				it = m_pGameObjects.erase(it);
				DELETE_POINTER(pObject);
			}
			else ++it;
		}

		m_Cleanup = false;
	}
}