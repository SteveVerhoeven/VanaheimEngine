#include "VanirPCH.h"
#include "ViewportUI.h"

#include <Graphics.h>
#include <Mesh.h>
#include <Window.h>
#include <Scene.h>
#include <SceneCameraMovement.h>

#include "OpenSceneCommand.h"
#include "Vanir.h"
#include "AssetShelf.h"
#include <cmath>
#include <fstream>

ViewportUI::ViewportUI()
		   : UI("Viewport")
		   , m_MouseInWindow(false)
{}
ViewportUI::~ViewportUI()
{}

void ViewportUI::Initialize(const Vanir& /*vEditor*/)
{}
void ViewportUI::Update()
{}
void ViewportUI::FixedUpdate()
{}
void ViewportUI::ShowWindow()
{
	if (!m_RenderUI)
    {
        m_MouseInWindow = false;
        auto* camera = Locator::GetSceneManagerService()->GetActiveGameScene()->GetSceneCamera();
        if (auto* move = camera->GetComponent<SceneCameraMovement>()) move->SetMouseInViewport(false);
        m_axis = -1;
        return;
    }

	// Remove padding from the window
	PushStyle_RemovePadding();

	// Begin window with these flags
	ImGuiWindowFlags window_flags{};
	window_flags |= ImGuiWindowFlags_NoScrollbar;
	window_flags |= ImGuiWindowFlags_NoScrollWithMouse;
    BeginWindowBase(window_flags);
    if(ImGui::GetCurrentWindow()->SkipItems){
        m_MouseInWindow=false;
        m_axis=-1;
        auto* eye=Locator::GetSceneManagerService()->GetActiveGameScene()->GetSceneCamera();
        if(auto* move=eye->GetComponent<SceneCameraMovement>()) move->SetMouseInViewport(false);
        EndWindowBase(); ImGui::PopStyleVar();return;
    }
    ImGui::SetCursorPosX(ImGui::GetCursorPosX()+5.f);
    const char* modes[]={"W  Move","E  Rotate","R  Scale"};
    for(int i=0;i<3;i++){
        if(i) ImGui::SameLine();
        if(i==m_mode) ImGui::PushStyleColor(ImGuiCol_Button,IM_COL32(29,102,178,255));
        const bool pressed=ImGui::Button(modes[i]);
        if(i==m_mode) ImGui::PopStyleColor();
        if(pressed){m_mode=i;m_axis=-1;}
    }
    ImGui::SameLine();
    ImGui::Checkbox("Snap",&m_snap);
    if(ImGui::IsItemHovered()) ImGui::SetTooltip("Move 0.5 units  /  Rotate 15 degrees  /  Scale 0.1");
    ImGui::SameLine();
    m_frame=ImGui::Button("F  Frame");
    if(ImGui::GetWindowWidth()>540.f){
        ImGui::SameLine();
        ImGui::TextDisabled("RMB + WASD  Fly");
    }

    // Docked and floating viewports use the same letterboxed display.
    const auto available=ImGui::GetContentRegionAvail();
    const float width=(std::max)(1.f,(std::min)(available.x,available.y*16.f/9.f));
    const ImVec2 imageSize{width,width*9.f/16.f};
    const auto origin=ImGui::GetCursorPos();
    ImGui::SetCursorPos({origin.x+(available.x-imageSize.x)*.5f,origin.y+(available.y-imageSize.y)*.5f});

    // Display the image
	Graphics* pGraphics{ Locator::GetGraphicsService() };
	ID3D11ShaderResourceView* pSRV{ pGraphics->GetShaderResourceView_Game() };
	ImGui::Image(pSRV, imageSize);
    m_MouseInWindow=ImGui::IsItemHovered();
    const auto imageOrigin = ImGui::GetItemRectMin();

	// Drag Drop
	if(ImGui::BeginDragDropTarget())
	{
		if(const ImGuiPayload * payload{ ImGui::AcceptDragDropPayload("CONTENT_BROWSER_ITEM") })
		{
			const wchar_t* path{ (const wchar_t*)payload->Data };

			const std::filesystem::path relativeFilePath{ path };
			const std::filesystem::path preRelativeFilePath{ "../Game/Assets/" };
			const std::filesystem::path fullPath{ preRelativeFilePath / relativeFilePath };

			// Get the openscene command
			InputManager* pInputManager{ Locator::GetInputManagerService() };
			Command* pCommand{ pInputManager->GetCommand({ KeyboardButton::L_CTRL, KeyboardButton::O }) };
			OpenSceneCommand* pOpenSceneCommand{ dynamic_cast<OpenSceneCommand*>(pCommand) };
			if (_wcsicmp(fullPath.extension().c_str(),L".Vanaheim")!=0) Shelf::Drop(fullPath);
            else if (pOpenSceneCommand)
            {
                pOpenSceneCommand->SetPath(fullPath);
                pOpenSceneCommand->Execute();
            }
		}	

		ImGui::EndDragDropTarget();
	}

	DrawHandles(imageOrigin,imageSize,ImGui::GetMousePos(),
        m_MouseInWindow && ImGui::IsMouseClicked(0) && !ImGui::IsMouseDown(1),
        ImGui::IsMouseDragging(0,1.f),ImGui::IsMouseDown(0));
    if(ImGui::GetFrameCount()==11 && GetEnvironmentVariableA("VANAHEIM_SMOKE",nullptr,0))
    {
        // Exercise hit testing and a two-step drag on the real selection.
        auto* panel=Locator::GetEditorService()->GetUI<InspectorUI>();
        if(auto* object=panel->GetHighlightedCameraGameobject()){
            const bool hovered=m_MouseInWindow;
            m_MouseInWindow=true;
            auto* t=object->GetComponent<TransformComponent>();
            const auto start=t->GetPosition();
            const auto pivot=m_center;
            auto* list=ImGui::GetWindowDrawList();
            list->PushClipRect({0,0},{0,0},true);
            DrawHandles(imageOrigin,imageSize,pivot,true,false,true);
            DrawHandles(imageOrigin,imageSize,{pivot.x+12,pivot.y},false,true,true);
            DrawHandles(imageOrigin,imageSize,{pivot.x+24,pivot.y},false,true,true);
            const auto moved=t->GetPosition();
            bool valid=m_axis==3 && std::abs(moved.x-start.x)>.01f && panel->CanRestore(false);
            panel->Restore(false);
            valid=valid && t->GetPosition().x==start.x && !panel->CanRestore(false);
            panel->Restore(true);
            valid=valid && t->GetPosition().x==moved.x;
            panel->Restore(false);
            list->PopClipRect();
            m_axis=-1;
            m_MouseInWindow=hovered;
            std::ofstream(valid?"smoke-drag.txt":"smoke-errors.txt",std::ios::app)<<"Viewport drag, undo, redo: "<<valid<<std::endl;
        }
    }
    // Mouse check
	SceneCameraMovement* pSceneCameraMovement{ Locator::GetSceneManagerService()->GetActiveGameScene()->GetSceneCamera()->GetComponent<SceneCameraMovement>() };
	if (pSceneCameraMovement) pSceneCameraMovement->SetMouseInViewport(m_MouseInWindow);

    // Close window
	EndWindowBase();

	// Remove padding style
	ImGui::PopStyleVar();
}
 
void ViewportUI::DrawHandles(ImVec2 origin, ImVec2 size, ImVec2 mouse, bool click, bool dragging, bool held)
{
    using namespace DirectX;
    auto* inspector = Locator::GetEditorService()->GetUI<InspectorUI>();
    auto* selected = inspector->GetHighlightedCameraGameobject();
    if (!held || selected != m_dragTarget) m_axis = -1;
    auto* transform = selected ? selected->GetComponent<TransformComponent>() : nullptr;
    auto* camera = Locator::GetSceneCameraService();
    const auto& io=ImGui::GetIO();
    const bool keys=(m_MouseInWindow || ImGui::IsWindowFocused()) && !io.WantTextInput &&
        !ImGui::IsMouseDown(1) && m_axis<0 && !io.KeyCtrl && !io.KeyAlt;
    if(keys){
        if(ImGui::IsKeyPressed(ImGuiKey_W,false)) m_mode=0;
        if(ImGui::IsKeyPressed(ImGuiKey_E,false)) m_mode=1;
        if(ImGui::IsKeyPressed(ImGuiKey_R,false)) m_mode=2;
        if(ImGui::IsKeyPressed(ImGuiKey_F,false)) m_frame=true;
        if(ImGui::IsKeyPressed(ImGuiKey_Escape,false)){ inspector->SetHighlightedGameObject(nullptr);return; }
    }
    auto pick=[&](){
        inspector->Select(Locator::GetGraphicsService()->Pick(
            (mouse.x-origin.x)/size.x,(mouse.y-origin.y)/size.y),io.KeyCtrl);
    };
    if(!transform || !camera || selected->locked){ if(click) pick();return; }
    auto pos=transform->GetWorldPosition();
    float radius=1.f;
    if(auto* model=selected->GetComponent<ModelComponent>()){
        if(auto* mesh=model->GetMesh()){
            BoundingBox world;
            mesh->Bounds().Transform(world,XMLoadFloat4x4(&transform->GetWorld()));
            pos=world.Center;
            radius=(std::max)(.25f,XMVectorGetX(XMVector3Length(XMLoadFloat3(&world.Extents))));
        }
    }
    auto* eye=Locator::GetSceneManagerService()->GetActiveGameScene()->GetSceneCamera()->GetComponent<TransformComponent>();
    if(m_frame && eye!=transform){
        const float distance=1.2f*radius/(std::max)(.01f,std::sin(camera->GetFOV_Radians()*.5f));
        eye->Translate(XMVectorSubtract(XMLoadFloat3(&pos),XMVectorScale(XMLoadFloat3(&eye->GetForward()),distance)));
        camera->SetUpdateFlags(VIEW|VIEWINVERSE|VIEWPROJECTION|VIEWPROJECTIONINVERSE);
    }
    const auto vp=XMLoadFloat4x4(&camera->GetViewProjection());
    auto project=[&](XMFLOAT3 point,ImVec2& result){
        XMFLOAT4 clip;
        XMStoreFloat4(&clip,XMVector3Transform(XMLoadFloat3(&point),vp));
        if(clip.w<=.001f || clip.z<0 || clip.z>clip.w) return false;
        result={origin.x+size.x*.5f*(1+clip.x/clip.w),origin.y+size.y*.5f*(1-clip.y/clip.w)};
        return true;
    };
    ImVec2 center;
    if(!project(pos,center)){ if(click) pick();return; }
    m_center=center;
    auto* draw=ImGui::GetWindowDrawList();
    draw->PushClipRect(origin,{origin.x+size.x,origin.y+size.y},true);
    const ImU32 colors[]={IM_COL32(255,87,72,255),IM_COL32(96,232,133,255),IM_COL32(72,163,255,255)};
    const char* labels[]={"X","Y","Z"};
    const float dx=mouse.x-center.x,dy=mouse.y-center.y;
    const float length=(std::min)(60.f,(std::max)(34.f,size.y*.125f));
    float best=49.f;
    int hover=-1;
    ImVec2 axis[3]{},units[3]{};
    for(int i=0;i<3;++i){
        XMFLOAT3 end=pos;
        (i==0?end.x:i==1?end.y:end.z)+=.1f;
        ImVec2 tip;
        if(!project(end,tip)) continue;
        const float x=tip.x-center.x,y=tip.y-center.y,len=std::sqrt(x*x+y*y);
        if(len<.002f) continue;
        axis[i]={x/len,y/len};
        units[i]={.1f*x/(len*len),.1f*y/(len*len)};
        const float along=(dx*x+dy*y)/len;
        const float off=(dx*y-dy*x)/len;
        if(m_MouseInWindow && along>6 && along<length+7 && off*off<best){best=off*off;hover=i;}
    }
    if(m_MouseInWindow && dx*dx+dy*dy<49 && m_mode!=1) hover=3;
    if(click){
        if(hover<0){draw->PopClipRect();pick();return;}
        m_axis=hover;m_dragTarget=selected;m_start=mouse;m_recorded=false;
        m_initial=transform->GetPosition();
        if(m_mode==1){const auto r=transform->GetRotation(false);m_initial={r.x,r.y,r.z};}
        if(m_mode==2) m_initial=transform->GetScale();
        if(hover<3) m_unitsPerPixel=m_mode==0?units[hover]:axis[hover];
        else {
            const float depth=XMVectorGetW(XMVector3Transform(XMLoadFloat3(&pos),vp));
            m_unitsPerPixel={2*depth*std::tan(camera->GetFOV_Radians()*.5f)/size.y,0.f};
        }
    }
    const int active=m_axis>=0?m_axis:hover;
    if(active>=0) ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeAll);
    for(int i=0;i<3;++i){
        const float x=axis[i].x,y=axis[i].y;
        if(x==0 && y==0) continue;
        const ImVec2 tip{center.x+x*length,center.y+y*length};
        const auto color=i==active?IM_COL32(255,220,72,255):colors[i];
        draw->AddLine(center,tip,IM_COL32(10,15,20,190),5.f);
        draw->AddLine(center,tip,color,2.5f);
        if(m_mode==0) draw->AddTriangleFilled({tip.x+x*5,tip.y+y*5},{tip.x-x*7+y*5,tip.y-y*7-x*5},{tip.x-x*7-y*5,tip.y-y*7+x*5},color);
        else if(m_mode==1) draw->AddCircle(tip,6,color,16,3);
        else draw->AddRectFilled({tip.x-5,tip.y-5},{tip.x+5,tip.y+5},color);
        draw->AddText({tip.x+13*x-4,tip.y+13*y-7},color,labels[i]);
    }
    draw->AddCircleFilled(center,6,active==3?IM_COL32(255,220,72,255):IM_COL32_WHITE);
    draw->PopClipRect();
    if(m_axis<0 || !dragging) return;
    if(!m_recorded){inspector->RecordTransform();m_recorded=true;}
    const float mx=mouse.x-m_start.x,my=mouse.y-m_start.y;
    auto snap=[&](float v,float step){return m_snap?std::round(v/step)*step:v;};
    const float delta=mx*m_unitsPerPixel.x+my*m_unitsPerPixel.y;
    auto value=m_initial;
    float& component=m_axis==0?value.x:m_axis==1?value.y:value.z;
    if(m_mode==0){
        if(m_axis==3){
            const auto offset=XMVectorAdd(XMVectorScale(XMLoadFloat3(&eye->GetRight()),snap(mx*m_unitsPerPixel.x,.5f)),
                XMVectorScale(XMLoadFloat3(&eye->GetUp()),snap(-my*m_unitsPerPixel.x,.5f)));
            XMStoreFloat3(&value,XMVectorAdd(XMLoadFloat3(&m_initial),offset));
        }else component+=snap(delta,.5f);
        if(auto* parent=selected->Parent()){
            const auto basis=parent->GetComponent<TransformComponent>()->WorldNow();
            if(std::abs(XMVectorGetX(XMMatrixDeterminant(basis)))<1.e-8f)return;
            const auto localDelta=XMVector3TransformNormal(XMVectorSubtract(XMLoadFloat3(&value),XMLoadFloat3(&m_initial)),XMMatrixInverse(nullptr,basis));
            XMStoreFloat3(&value,XMVectorAdd(XMLoadFloat3(&m_initial),localDelta));
        }
        transform->Translate(value);
    }else if(m_mode==1){
        component+=snap(delta*.6f,15.f);transform->Rotate(value.x,value.y,value.z);
    }else{
        const float factor=(std::max)(.01f,1.f+snap((m_axis==3?mx-my:delta)*.01f,.1f));
        if(m_axis==3){value.x*=factor;value.y*=factor;value.z*=factor;}
        else component*=factor;
        transform->Scale(value);
    }
}
