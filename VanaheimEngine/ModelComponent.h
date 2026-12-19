#pragma once
#include "Component.h"
#include <string>

class Mesh;
class Scene;
class Texture;
class Material;
class ModelComponent final : public Component
{
	public:
		ModelComponent();
		ModelComponent(const std::string& path);
		ModelComponent(Mesh* pMesh);
		virtual ~ModelComponent() = default;

		ModelComponent(const ModelComponent&) = delete;
		ModelComponent(ModelComponent&&) noexcept = delete;
		ModelComponent& operator=(const ModelComponent&) = delete;
		ModelComponent& operator=(ModelComponent&&) noexcept = delete;

		void Render();
        void RuntimeUpdate(float seconds) override;
		
		void AddMaterial(Material* pMaterial);
		void SetMesh(Mesh* pMesh) { m_pMesh = pMesh; };

		void RelinkSource(const std::string& path){m_FilePath=path;}
        const std::string& GetFilePath() const { return m_FilePath; }
		Mesh* GetMesh() const { return m_pMesh; }
		Material* GetMaterial() const { return m_pMaterial; }

		// Serialization
		//void Serialize(YAML::Emitter& out) override;

	protected:
		virtual void Initialize(Scene* pParentScene) override;
		virtual void PostInitialize(Scene* pParentScene) override;
		virtual void Update(const float elapsedSec) override;
		virtual void FixedUpdate(const float timeEachUpdate) override;

	private:
		friend class SceneSerializer;

		Mesh* m_pMesh;
		Material* m_pMaterial;
		std::string m_FilePath;
		std::vector<Texture*> m_pTextures;
};