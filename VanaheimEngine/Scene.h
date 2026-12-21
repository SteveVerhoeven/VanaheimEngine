#pragma once
#include "LightingSettings.h"
#include <memory>
class SceneRenderer;

class Mesh;
class Line;
class Material;
class Material_ProcGen;
class GameObject;
namespace Components { enum class Kind; }
class Scene
{
	public:
		Scene();
		virtual ~Scene();

		Scene(const Scene& other) = delete;
		Scene(Scene&& other) = delete;
		Scene& operator=(const Scene& other) = delete;
		Scene& operator=(Scene&& other) = delete;

		virtual void Initialize();
        std::weak_ptr<int> Contents() const { return m_contents; }
		virtual void PostInitialize();
		virtual void Update(const float elapsedSec);
		virtual void FixedUpdate(const float timeEachUpdate);
		virtual void LateUpdate();
		virtual void Render() const;
		void EnableShadows(bool enabled) { m_shadowsEnabled = enabled; }
		bool AreShadowsEnabled() const { return m_shadowsEnabled; }
		const LightingSettings& GetLighting() const { return m_lighting; }
		void SetLighting(const LightingSettings& settings) { m_lighting = settings; }
		LightingSettings ResolveLighting() const;
        void PrepareRender();
		HRESULT GetEnvironmentStatus() const;
        HRESULT GetShadowStatus() const;
		unsigned int Culled() const;
        unsigned int GetShadowDraws() const;
        unsigned ShadowCulled() const;
        void UseReferenceShadows(bool enabled);

		// Add prefabs
		void AddEmptyGameObject();
		void AddCamera();
		GameObject* AddLight(Components::Kind kind, const DirectX::XMFLOAT3& position = {});
		
		void AddGameObject(GameObject* pGameObject);
		void RemoveGameObject(GameObject* pObject);
		GameObject* GetObjectByName(const std::string& name) const;
		const std::vector<GameObject*>& GetObjects() const { return m_pGameObjects; }

		void ActivateScene() { m_IsActive = true; }
		void DeactivateScene() { m_IsActive = false; }
		
		void CreateLineObject(const std::string& name, const DirectX::XMFLOAT3& possition, Line* pLine);

		void SetSceneCamera(GameObject* pCamera) { m_pSceneCameraGO = pCamera; }
		GameObject* GetSceneCamera() const { return m_pSceneCameraGO; }

		void SetCleanSeneFlag() { m_Cleanup = true; }

	protected:
		void CreateCamera(const std::string& name, const DirectX::XMFLOAT3& position, const bool isMainCamera);
		void CreateSceneCamera(const std::string& name, const DirectX::XMFLOAT3& position);
		void Create3DObject(const std::string& name, const DirectX::XMFLOAT3& position, const std::string& meshPath, Material* pMaterial);
		void Create3DObject(const std::string& name, const DirectX::XMFLOAT3& possition, Mesh* pMesh, Material* pMaterial);

	private:
        friend class EditorSession;
		friend class SceneSerializer;
        friend class EditorHistory;
        std::shared_ptr<int> m_contents = std::make_shared<int>(0);
        friend class SceneManager;
        std::unique_ptr<GameObject> m_navigationCamera;

		LightingSettings m_lighting{},m_frameLighting{};
		bool m_shadowsEnabled = false;
		std::unique_ptr<SceneRenderer> m_renderer;
		bool m_Cleanup;
		bool m_IsActive;
		std::string m_Name;
		GameObject* m_pSceneCameraGO;
		std::vector<GameObject*> m_pGameObjects{};

		void CleanScene();
};