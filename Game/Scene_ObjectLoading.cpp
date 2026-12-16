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
	pGameObject->AddComponent(pModelComponent);
	AddGameObject(pGameObject);

	// Exercise the integrated shadow pipeline in the existing object-loading demo.
	EnableShadows(true);
	ActivateScene();
	Scene::Initialize();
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