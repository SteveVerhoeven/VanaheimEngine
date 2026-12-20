#pragma once
#include "UI.h"
#include "GizmoPose.h"
#include <iosfwd>

class ViewportUI final : public UI
{
	public:
		ViewportUI();
		~ViewportUI();

		ViewportUI(const ViewportUI&) = delete;
		ViewportUI& operator=(const ViewportUI&) = delete;
		ViewportUI(ViewportUI&&) = delete;
		ViewportUI& operator=(ViewportUI&&) = delete;

		void Initialize(const Vanir& vEditor) override;
		void Update() override;
		void FixedUpdate() override;
		void ShowWindow() override;
        void SmokeViews(int frame,Scene& scene,InspectorUI& panel);
        void SmokeSnap(int frame,Scene& scene,InspectorUI& panel);
        void SmokeGizmos(int frame,Scene& scene,InspectorUI& panel);
        float PlacementStep() const {return m_snap || ImGui::GetIO().KeyCtrl?m_moveStep:0.f;}
        void ReadPreferences(std::istream& in);
        void WritePreferences(std::ostream& out) const;
		
		bool GetIsMouseInViewport() const { return m_MouseInWindow; }

	protected:

	private:
		bool m_MouseInWindow;
        GameObject* m_dragTarget = nullptr;
        int m_axis = -1;
        ImVec2 m_unitsPerPixel{}, m_start{};
        GizmoPose m_press;
        unsigned long long m_beforeDrag=0;
        int m_mode=0,m_snapTarget=0;
        bool m_snap=false, m_frame=false, m_recorded=false;
        void DrawHandles(ImVec2 origin, ImVec2 size, ImVec2 mouse, bool click, bool dragging, bool held);
        void Navigate(ImVec2 origin,ImVec2 size);
        bool m_grid=false,m_box=false,m_copyDrag=false;
        DirectX::XMFLOAT3 m_anchor{};
        bool Orientation(ImVec2 origin,ImVec2 size);
        ImVec2 m_corner{};
        struct Bookmark { DirectX::XMFLOAT3 position; DirectX::XMFLOAT4 angles; bool saved=false; float ortho=0; };
        Bookmark m_slots[4]{},m_perspective{};
        std::weak_ptr<int> m_viewDocument;
        bool SetView(Scene& scene,GameObject* selection,int face);
        ImVec2 m_center{},m_second{},m_pivot{};
        float m_moveStep=.5f,m_angleStep=15.f,m_scaleStep=.1f,m_size=1.f;
        bool m_local=false,m_origin=false;
        DirectX::XMFLOAT3 m_dirs[3]{};
};