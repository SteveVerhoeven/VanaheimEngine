#include "GamePCH.h"
#include "Scene_ObjectLoading.h"

#include "Material_Basic.h"

Scene_ObjectLoading::Scene_ObjectLoading()
		   : Scene()
{}
Scene_ObjectLoading::~Scene_ObjectLoading()
{}

void Scene_ObjectLoading::Initialize()
{
	GameObject* pGameObject{ new GameObject("Coldwatch Lighting Benchmark") };
	ModelComponent* pModelComponent{ new ModelComponent("../VanaheimEngine/Resources/Meshes/ColdwatchBenchmark.obj")};
	pModelComponent->AddMaterial(new Material_Basic());
	auto* material = dynamic_cast<Material_Basic*>(pModelComponent->GetMaterial());
	if (material && material->GetEffect() && material->GetEffect()->IsValid())
	{
		auto* concrete = material->GetEffect()->GetVariableByName("gUseConcrete")->AsScalar();
		if (concrete->IsValid()) concrete->SetBool(true);
		material->SetSurfaceProperties(0.82f, 0.0f);
	}
	pGameObject->AddComponent(pModelComponent);
	AddGameObject(pGameObject);

	// Exercise the integrated shadow pipeline in the existing object-loading demo.
	LightingSettings lighting;
	lighting.exposure = 0.95f;
	lighting.fogDensity = 0.003f;
	SetLighting(lighting);
	EnableShadows(true);
	ActivateScene();
	Scene::Initialize();
	auto* transform = GetSceneCamera()->GetComponent<TransformComponent>();
	transform->Translate(0.0f, 9.0f, -32.0f);
	transform->Rotate(10.0f, 0.0f, 0.0f);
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