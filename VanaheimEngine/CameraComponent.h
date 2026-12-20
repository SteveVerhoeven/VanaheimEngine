#pragma once
#include "Component.h"

enum Update_Flags
{
	NO_UPDATE			  = 0,
	VIEW				  = 1 << 0,
	PROJECTION			  = 1 << 1,
	VIEWPROJECTION		  = 1 << 2,
	VIEWINVERSE			  = 1 << 3,
	VIEWPROJECTIONINVERSE = 1 << 4,
};
DEFINE_ENUM_FLAG_OPERATORS(Update_Flags)

class Scene;
class CameraComponent final : public Component
{
	public:
		CameraComponent();
		virtual ~CameraComponent() = default;

		CameraComponent(const CameraComponent&) = delete;
		CameraComponent(CameraComponent&&) noexcept = delete;
		CameraComponent& operator=(const CameraComponent&) = delete;
		CameraComponent& operator=(CameraComponent&&) noexcept = delete;

		void SetUpdateFlags(const Update_Flags& flags);

		const DirectX::XMFLOAT4X4& GetView();
		const DirectX::XMFLOAT4X4& GetProjection();
		const DirectX::XMFLOAT4X4& GetViewProjection();
		const DirectX::XMFLOAT4X4& GetViewInverse();
		const DirectX::XMFLOAT4X4& GetViewProjectionInverse();

		bool previewEnabled=true;
        bool activeInGame=false;
        float OrthoHeight() const { return m_ortho; }
        void SetOrthoHeight(float height){m_ortho=height;SetUpdateFlags(PROJECTION|VIEWPROJECTION|VIEWPROJECTIONINVERSE);}
        float GetNear() const { return m_Near; }
		float GetFar() const { return m_Far; }
		float GetFOV_Radians() const { return m_FOV; }
		float GetFOV_Degrees() const { return DirectX::XMConvertToDegrees(m_FOV); }

		void SetNear(const float nearValue) { m_Near = nearValue; SetUpdateFlags(PROJECTION | VIEWPROJECTION | VIEWPROJECTIONINVERSE); }
		void SetFar(const float farValue) { m_Far = farValue; SetUpdateFlags(PROJECTION | VIEWPROJECTION | VIEWPROJECTIONINVERSE); }
		void SetFOV(const float fovValue) { m_FOV = fovValue; SetUpdateFlags(PROJECTION | VIEWPROJECTION | VIEWPROJECTIONINVERSE); }

		bool GetIsMainCamera() const { return m_IsSceneCamera; }
		void SetIsMainCamera(const bool isMainCamera);

		void SetView(const DirectX::XMFLOAT4X4& view) { m_View = view; };
		void SetProjection(const DirectX::XMFLOAT4X4& projection) { m_Projection = projection; };
		void SetViewProjection(const DirectX::XMFLOAT4X4& vp) { m_ViewProjection = vp; };
		void SetViewInverse(const DirectX::XMFLOAT4X4& vi) { m_ViewInverse = vi; };
		void SetViewProjectionInverse(const DirectX::XMFLOAT4X4& vpi) { m_ViewProjectionInverse = vpi; };

		// Serialization
		//void Serialize(YAML::Emitter& out) override;

	protected:
		virtual void Initialize(Scene* pParentScene) override;
		virtual void PostInitialize(Scene* pParentScene) override;
		virtual void Update(const float elapsedSec) override;
		virtual void FixedUpdate(const float timeEachUpdate) override;

	private:
		friend class SceneSerializer;

		float m_ortho=0.f;
        bool m_IsSceneCamera;
		Update_Flags m_UpdateFlags;
		float m_Near,
			  m_Far,
			  m_FOV;
		DirectX::XMFLOAT4X4 m_View,
							m_Projection,
							m_ViewProjection,
							m_ViewInverse,
							m_ViewProjectionInverse;

		bool HasFlag(const Update_Flags& flag);
		void RemoveFlag(const Update_Flags& flag);
};