#include "VanaheimPCH.h"
#include "SceneManager.h"
#include "Scene.h"
#include "GameObject.h"
#include "TransformComponent.h"
#include "CameraComponent.h"
#include <cmath>
#include "FrameBackend.h"
#include "Application.h"

//#include "../Vanir/InspectorUI.h"
//#include "../Vanir/Vanir.h"

SceneManager::SceneManager()
			 : m_pGameScenes(std::vector<Scene*>())
			 , m_pMenuScenes(std::vector<Scene*>())
			 , m_ActiveGameSceneIndex()
			 , m_ActiveMenuSceneIndex()
			 , m_MenuActive(true)
			 , m_GameActive(false)
			 , m_pUIManager(nullptr)
{}
SceneManager::~SceneManager()
{
	for (Scene* pScene : m_pMenuScenes)
		DELETE_POINTER(pScene);

	for (Scene* pScene : m_pGameScenes)
		DELETE_POINTER(pScene);

	m_pMenuScenes.clear();
	m_pGameScenes.clear();
}

void SceneManager::Initialize()
{

	for (Scene* pScene : m_pMenuScenes)
		pScene->Initialize();

	for (Scene* pScene : m_pGameScenes)
		pScene->Initialize();
}
void SceneManager::PostInitialize()
{
	for (Scene* pScene : m_pMenuScenes)
		pScene->PostInitialize();

	for (Scene* pScene : m_pGameScenes)
		pScene->PostInitialize();
}
void SceneManager::Update(const float elapsedSec)
{
    if(Playing())return;
	for (Scene* pScene : m_pMenuScenes)
		pScene->Update(elapsedSec);

	for (Scene* pScene : m_pGameScenes)
		pScene->Update(elapsedSec);
}
void SceneManager::FixedUpdate(const float timeEachUpdate)
{
    if(Playing())return;
	for (Scene* pScene : m_pMenuScenes)
		pScene->FixedUpdate(timeEachUpdate);

	for (Scene* pScene : m_pGameScenes)
		pScene->FixedUpdate(timeEachUpdate);
}
void SceneManager::LateUpdate()
{
    if(Playing())return;
	for (Scene* pScene : m_pMenuScenes)
		pScene->LateUpdate();

	for (Scene* pScene : m_pGameScenes)
		pScene->LateUpdate();
}
bool SceneManager::Render(Application& vEditor, FrameBackend& backend)
{	
	backend.ClearBackbuffer();
	vEditor.Prerender();
	
    auto finishFrame=[&](const Scene* scene,bool cleanPlayFrame=false){
        auto& sample=backend.profiler.current;
        sample.playing=Playing();
        if(scene){
            sample.shadows=scene->GetShadowDraws();
            sample.shadowCulled=scene->ShadowCulled();
            sample.culled=scene->Culled();
        }
        backend.SetMainRenderTarget();
        backend.profiler.UI();
        vEditor.Render();
        if(cleanPlayFrame)backend.ShowPlayScreenshot();
        backend.ShowCinematic(cleanPlayFrame);
        vEditor.Postrender();
        backend.profiler.Present();
        backend.PresentBackbuffer();
    };
    if(Playing()){
        backend.SetGameRenderTarget();
        Locator::GetResourceManagerService()->ResetInstancedMeshes();
        // Pan the actual render camera in the disposable CI yard only.
        // Refresh its vectors before drawing and restore the Play pose after resolving.
        GameObject* probeCamera=nullptr;
        TransformComponent* probeEye=nullptr;
        DirectX::XMFLOAT4 probePose{};
        if(GetEnvironmentVariableA("VANAHEIM_CINEMATIC_PROBE",nullptr,0) &&
           GetEnvironmentVariableA("GITHUB_ACTIONS",nullptr,0)){
            if(auto* lens=Locator::GetSceneCameraService())
                if((probeCamera=lens->GetParentObject()))
                    probeEye=probeCamera->GetComponent<TransformComponent>();
            if(probeEye){
                static const auto start=GetTickCount64();
                const auto seconds=static_cast<float>(GetTickCount64()-start)*.001f;
                probePose=probeEye->GetLocalRotationRadians();
                auto pan=probePose;
                pan.y+=.23f*std::sin(seconds*2.f);
                probeEye->SetLocalRotation(pan);
                probeCamera->FixedUpdate(0.f);
            }
        }
        m_playScene->PrepareRender();
        m_playScene->Render();
        const bool ok=backend.ResolveGame(m_playScene->GetLighting());
        if(probeEye){
            probeEye->SetLocalRotation(probePose);
            probeCamera->FixedUpdate(0.f);
        }
        finishFrame(m_playScene,ok);
        return ok;
    }
	SetSceneCameraAsMain();
	backend.SetGameRenderTarget();		// Set the render target for the viewport in the UI
	// Shadow depth is camera-independent; generate once, then reuse for both views.
	for (auto* scene : m_pMenuScenes) scene->PrepareRender();
	for (auto* scene : m_pGameScenes) scene->PrepareRender();
	for (Scene* pScene : m_pMenuScenes)
		pScene->Render();
	
	for (Scene* pScene : m_pGameScenes)
		pScene->Render();
	
	const auto* activeScene = GetActiveGameScene();
	const LightingSettings lighting = activeScene ? activeScene->GetLighting() : LightingSettings{};
	bool success = backend.ResolveGame(lighting);
	if (vEditor.PreSideCamRender())
	{
		Locator::GetResourceManagerService()->ResetInstancedMeshes();
		backend.SetCameraRenderTarget();	// Set the render target for the camera viewport in the UI
		for (Scene* pScene : m_pMenuScenes)
			pScene->Render();

		for (Scene* pScene : m_pGameScenes)
			pScene->Render();
		
		success = backend.ResolveCamera(lighting) && success;
		SetSceneCameraAsMain();
	}
	
    finishFrame(activeScene);
	return success;
}

void SceneManager::DeactivateAllGameScenes()
{
	for (Scene* pScene : m_pGameScenes)
		pScene->DeactivateScene();

	m_GameActive = false;
}
void SceneManager::DeactivateAllMenuScenes()
{
	for (Scene* pScene : m_pMenuScenes)
		pScene->DeactivateScene();

	m_MenuActive = false;
}

void SceneManager::ActivateNextGameScene()
{
	// Deactivate current scene
	m_pGameScenes[size_t(m_ActiveGameSceneIndex)]->DeactivateScene();

	// Increment index that remembers which scene the game is on
	m_ActiveGameSceneIndex++;

	// Activate the new current scene
	m_pGameScenes[size_t(m_ActiveGameSceneIndex)]->ActivateScene();
}

void SceneManager::ActivateGameSceneByIndex(const size_t sceneIndex)
{
	m_pGameScenes[sceneIndex]->ActivateScene();
	m_ActiveGameSceneIndex = int(sceneIndex);

	m_GameActive = true;
}
void SceneManager::ActivateMenuSceneByIndex(const size_t sceneIndex)
{
	m_pMenuScenes[sceneIndex]->ActivateScene();
	m_ActiveMenuSceneIndex = int(sceneIndex);

	m_MenuActive = true;
}

Scene* SceneManager::ReplaceCurrentGameSceneByNewOne()
{
	// Old scene
	Scene* pCurrentScene{ GetActiveGameScene() };

	// New Scene
	Scene* pNewScene{ new Scene() };
	m_pGameScenes.emplace_back(pNewScene);

	// Get old active scene & deactivate that one
	pCurrentScene->DeactivateScene();

	// Set scene camera
	if (pCurrentScene->m_navigationCamera)
        pNewScene->m_navigationCamera = std::move(pCurrentScene->m_navigationCamera);
    else
        pNewScene->Initialize();
    GameObject* pCameraGameObject = pNewScene->m_navigationCamera.get();
    pCameraGameObject->SetParentScene(pNewScene);
    pNewScene->SetSceneCamera(pCameraGameObject);

	Locator::ProvideRenderCameraService(pCameraGameObject->GetComponent<CameraComponent>());

	// Destroy old active scene
	//std::vector<Scene*>::iterator result = std::find(m_pGameScenes.begin(), m_pGameScenes.end(), pCurrentScene);
	//m_pGameScenes.erase(result);
	//DELETE_POINTER(pCurrentScene);
	DestroyOldGameScene(pCurrentScene);

	// Activate new scene
	//SetActiveGameSceneIndex(m_pGameScenes.size() - 1);
	//pNewScene->ActivateScene();
	ActivateNewScene(pNewScene);

	// Delete Resources from old scene
	Locator::GetResourceManagerService()->ClearResources(true);

	return m_pGameScenes[m_ActiveGameSceneIndex];
}

Scene* SceneManager::CreateNewGameScene()
{
	// New Scene
	Scene* pNewScene{ new Scene() };
	m_pGameScenes.emplace_back(pNewScene);

	return pNewScene;
}

void SceneManager::DestroyOldGameScene(Scene* pScene)
{
	std::vector<Scene*>::iterator result = std::find(m_pGameScenes.begin(), m_pGameScenes.end(), pScene);
	m_pGameScenes.erase(result);
	DELETE_POINTER(pScene);
}

void SceneManager::ActivateNewScene(Scene* pToActivateScene)
{
	if (!pToActivateScene || m_pGameScenes.empty() || m_pGameScenes.size() - 1 > INT_MAX) return;
	SetActiveGameSceneIndex(static_cast<int>(m_pGameScenes.size() - 1));
	pToActivateScene->ActivateScene();
}

void SceneManager::SetSceneCameraAsMain()
{
	Scene* pScene{ GetActiveGameScene() };
	GameObject* pCameraObject{ pScene->GetSceneCamera() };

	Locator::ProvideRenderCameraService(pCameraObject->GetComponent<CameraComponent>());
}