#pragma once
#include "LightingSettings.h"

class Mesh;
class Line;
class Material;
class Material_ProcGen;
class GameObject;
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
		virtual void PostInitialize();
		virtual void Update(const float elapsedSec);
		virtual void FixedUpdate(const float timeEachUpdate);
		virtual void LateUpdate();
		virtual void Render() const;
		void EnableShadows(bool enabled) { m_shadowsEnabled = enabled; }
		bool AreShadowsEnabled() const { return m_shadowsEnabled; }
		const LightingSettings& GetLighting() const { return m_lighting; }
		void SetLighting(const LightingSettings& settings) { m_lighting = settings; }
		HRESULT GetShadowStatus() const { return m_shadowStatus; }
		HRESULT RenderShadowCasters(ID3D11ShaderResourceView* shadowMap, const DirectX::XMFLOAT4X4& lightMatrix, UINT resolution) const;

		// Add prefabs
		void AddEmptyGameObject();
		void AddCamera();
		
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
		friend class SceneSerializer;

		LightingSettings m_lighting{};
		bool m_shadowsEnabled = false;
		mutable HRESULT m_shadowStatus = S_FALSE;
		mutable ID3D11DepthStencilView* m_shadowDepth = nullptr;
		mutable ID3D11ShaderResourceView* m_shadowView = nullptr;
		bool m_Cleanup;
		bool m_IsActive;
		std::string m_Name;
		GameObject* m_pSceneCameraGO;
		std::vector<GameObject*> m_pGameObjects{};

		void CleanScene();
};