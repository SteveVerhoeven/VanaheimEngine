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

	// A separate material instance exercises the complete PBR asset path.
	auto* steelObject = new GameObject("Weathered steel loading bay");
	auto* steelModel = new ModelComponent("../Game/Assets/Meshes/BenchmarkSteel.obj");
	auto* steel = new Material_Basic();
	steel->SetName("Benchmark weathered steel");
	steelModel->AddMaterial(steel);
	steel = dynamic_cast<Material_Basic*>(steelModel->GetMaterial());
	if (steel)
	{
		HRESULT hr = steel->LoadPBRTextures("../Game/Assets/Textures/BenchmarkSteelBase.bmp",
			"../Game/Assets/Textures/BenchmarkSteelMR.bmp", "../Game/Assets/Textures/BenchmarkSteelNormal.bmp");
		LOG_HRESULT(hr, "Benchmark steel textures", __FILE__, std::to_string(__LINE__));
		steel->SetSurfaceProperties(1.0f, 1.0f);
	}
	steelObject->AddComponent(steelModel);
	AddGameObject(steelObject);

	// Exercise the integrated shadow pipeline in the existing object-loading demo.
	LightingSettings lighting;
	lighting.exposure = 0.95f;
	lighting.fogDensity = 0.0018f;
	lighting.intensity = 3.2f;
	lighting.ambient[0] = 0.20f;
	lighting.ambient[1] = 0.22f;
	lighting.ambient[2] = 0.24f;
	SetLighting(lighting);
	EnableShadows(true);
	ActivateScene();
	Scene::Initialize();
	auto* transform = GetSceneCamera()->GetComponent<TransformComponent>();
	transform->Translate(0.0f, 5.0f, -34.0f);
	transform->Rotate(6.0f, 0.0f, 0.0f);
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