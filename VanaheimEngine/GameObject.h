#pragma once
#include <string>
#include <atomic>
#include <memory>
#include <vector>

class Scene;
class Component;
class TransformComponent;
class ModelComponent;
class RenderComponent;
class NameComponent;
class GameObject final
{
	public:
		GameObject();
		GameObject(const std::string& name = "");
		GameObject(const DirectX::XMFLOAT3& position = { 0, 0, 0 }, 
				   const DirectX::XMFLOAT4& rotation = { 0, 0, 0, 0 }, 
				   const DirectX::XMFLOAT3& scale = { 1, 1, 1 },
				   const std::string& name = "");
		~GameObject();

		GameObject(const GameObject& other) = delete;
		GameObject(GameObject&& other) = delete;
		GameObject& operator=(const GameObject& other) = delete;
		GameObject& operator=(GameObject&& other) = delete;

		std::weak_ptr<int> Lifetime() const { return m_lifetime; }
        void Initialize();
		void PostInitialize();
		void Update(const float elapsedSec);
		void FixedUpdate(const float timeEachUpdate);
		void RuntimeUpdate(float seconds);
        void Render() const;

		void SetParentScene(Scene* const pParentScene) { m_pParentScene = pParentScene; }
		Scene* GetParentScene() const { return m_pParentScene; }

		using Id=unsigned long long;
        static unsigned LiveCount(){return live.load();}
        Id ObjectId() const { return m_id; }
        GameObject* Parent() const { return m_parentLife.expired()?nullptr:m_parent; }
        bool Reparent(GameObject* target,bool preserve=true);
        std::string folder;
        // A node key belongs to the prefab hierarchy, independent of the scene ID.
        // Only instance roots carry a source. The scene remains usable offline.
        struct PrefabLink {
            std::string key,source,revision,baseline;
            bool operator==(const PrefabLink& other)const{
                return key==other.key && source==other.source &&
                    revision==other.revision && baseline==other.baseline;
            }
        };
        PrefabLink prefab;
        DirectX::XMFLOAT3 editorPivot{};
        bool customPivot=false;
        bool hidden=false,locked=false;
        bool favourite=false; // Scene bookmark, never inherited by a new ID.
        bool Hidden() const {
            if(m_filtered)return true;
            for(auto* obj=this;obj;obj=obj->Parent())if(obj->hidden)return true;
            return false;
        }
        void SetRemoveFlag() { m_ToBeRemoved = true; }
		bool GetToBeRemoved() const { return m_ToBeRemoved; }

		void AddComponent(Component* pComponent);
		template <class T>
		T* GetComponent() const;
		template <class T>
		std::vector<T*> GetComponents() const;
		template <class T>
		bool HasComponent() const;
		template <class T>
		void RemoveComponent();
		template <class T>
		T* RequiresComponent();

	protected:

	private:
        friend class SceneSerializer;
        friend class EditorHistory;
        inline static std::atomic<Id> serial{1};
        inline static std::atomic<unsigned> live{0};
        Id m_id=serial.fetch_add(1);
        GameObject* m_parent=nullptr;
        std::weak_ptr<int> m_parentLife;
        std::shared_ptr<int> m_lifetime = std::make_shared<int>(0);
		bool m_ToBeRemoved;
        bool m_filtered=false;

		Scene* m_pParentScene;
		std::vector<Component*> m_pComponents;
		
		TransformComponent* Check_AddComponent_TransformComponent(const DirectX::XMFLOAT3& position,
																  const DirectX::XMFLOAT4& rotation,
																  const DirectX::XMFLOAT3& scale);
		ModelComponent* Check_AddComponent_ModelComponent(const std::string& path);
		RenderComponent* Check_AddComponent_RenderComponent();
		NameComponent* Check_AddComponent_NameComponent(const std::string& name);
};

template<class T>
inline T* GameObject::GetComponent() const
{
	for (Component* pComp : m_pComponents)
	{
		T* pTComponent = dynamic_cast<T*>(pComp);
		if (pTComponent)
			return pTComponent;
	}
	return nullptr;
}
template<class T>
inline std::vector<T*> GameObject::GetComponents() const
{
	std::vector<T*> pTComponents{};
	for (Component* pComp : m_pComponents)
	{
		T* pTComponent = dynamic_cast<T*>(pComp);
		if (pTComponent)
			pTComponents.push_back(pTComponent);
	}
	return pTComponents;
}
template<class T>
inline bool GameObject::HasComponent() const
{
	T* pComponent{ GetComponent<T>() };
	if (pComponent)
		return true;
	else
		return false;
}
template<class T>
inline void GameObject::RemoveComponent()
{
    for (auto it = m_pComponents.begin(); it != m_pComponents.end(); ++it)
    {
        if (auto* component = dynamic_cast<T*>(*it))
        {
            m_pComponents.erase(it);
            delete component;
            return;
        }
    }
}

template<class T>
inline T* GameObject::RequiresComponent()
{
	T* pComponent = new T();
	AddComponent(pComponent);

	return pComponent;
}
