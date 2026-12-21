#include "VanirPCH.h"
#include "CameraTools.h"
#include "Blockout.h"
#include "SnapTarget.h"
#include "Shortcuts.h"
#include "PanelTools.h"
#include "ViewportUI.h"
#include "EditorHistory.h"
#include "ColliderPreview.h"

#include <Graphics.h>
#include <Mesh.h>
#include <Material_Basic.h>
#include "MoveCameraCommand.h"
#include <Window.h>
#include <Scene.h>
#include <SceneCameraMovement.h>

#include "OpenSceneCommand.h"
#include "Vanir.h"
#include "AssetShelf.h"
#include "ControlHelp.h"
#include <algorithm>
#include <iomanip>
#include <cmath>
#include <fstream>

namespace {
constexpr const char* viewNames[]={"Left","Right","Bottom","Top","Front","Back","Perspective"};
}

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
void ViewportUI::ReadPreferences(std::istream& in)
{
    std::string version;
    int snap=0,local=0;
    float move=0,angle=0,scale=0,speed=0;
    // Parse the optional extension as a unit. Old files stop after the accent.
    if(!(in>>version) || version!="viewport1" || !(in>>snap>>local>>move>>angle>>scale>>speed))return;
    if((snap!=0 && snap!=1) || (local!=0 && local!=1) ||
       !std::isfinite(move) || !std::isfinite(angle) || !std::isfinite(scale) || !std::isfinite(speed))return;
    m_snap=snap!=0;
    m_local=local!=0;
    m_moveStep=std::clamp(move,.01f,5.f);
    m_angleStep=std::clamp(angle,1.f,90.f);
    m_scaleStep=std::clamp(scale,.01f,1.f);
    MoveCameraCommand::speedFactor=std::clamp(speed,.1f,8.f);
}

void ViewportUI::WritePreferences(std::ostream& out) const
{
    out<<"viewport1 "<<int(m_snap)<<' '<<int(m_local)<<' '<<std::setprecision(9)
       <<m_moveStep<<' '<<m_angleStep<<' '<<m_scaleStep<<' '<<MoveCameraCommand::speedFactor;
}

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
    static bool maximized=false;
    if(!ImGui::GetIO().WantTextInput && Shortcuts::Hit(Shortcuts::Maximize))maximized=!maximized;
    if(maximized){
        auto* screen=ImGui::GetMainViewport();
        ImGui::SetNextWindowViewport(screen->ID);
        ImGui::SetNextWindowPos(screen->WorkPos);
        ImGui::SetNextWindowSize(screen->WorkSize);
        ImGui::Begin("##Maximized viewport",nullptr,window_flags|ImGuiWindowFlags_NoDecoration|ImGuiWindowFlags_NoDocking|ImGuiWindowFlags_NoSavedSettings);
        if(ImGui::Button(Shortcuts::Label("Restore",Shortcuts::Maximize).c_str()))maximized=false;
        ImGui::SameLine();
    }else BeginWindowBase(window_flags);
    if(ImGui::GetCurrentWindow()->SkipItems){
        m_MouseInWindow=false;
        m_axis=-1;
        auto* eye=Locator::GetSceneManagerService()->GetActiveGameScene()->GetSceneCamera();
        if(auto* move=eye->GetComponent<SceneCameraMovement>()) move->SetMouseInViewport(false);
        EndWindowBase(); ImGui::PopStyleVar();return;
    }
    ImGui::SetCursorPosX(ImGui::GetCursorPosX()+5.f);
    auto* graphics=Locator::GetGraphicsService();
    m_frame=false;
    if(PanelTools::Fold("Transform tools",editorLayout.viewTools)){
        const Shortcuts::Action actions[]={Shortcuts::Move,Shortcuts::Rotate,Shortcuts::Scale};
        for(int i=0;i<3;i++){
            PanelTools::ContinueRow(4.7f);
            if(i==m_mode) ImGui::PushStyleColor(ImGuiCol_Button,ImGui::GetStyleColorVec4(ImGuiCol_HeaderActive));
            const auto label=std::string(Shortcuts::Key(actions[i]))+"  "+Shortcuts::commands[actions[i]].title;
            const bool pressed=ImGui::Button(label.c_str());
            ControlHelp::Describe(i==0?"Move the selection":i==1?"Rotate the selection":"Scale the selection",Shortcuts::Key(actions[i]));
            if(i==m_mode) ImGui::PopStyleColor();
            if(pressed){m_mode=i;m_axis=-1;}
        }
        PanelTools::ContinueRow(4.f);
        ImGui::Checkbox("Snap",&m_snap);
        if(ImGui::IsItemHovered()) ImGui::SetTooltip("Ctrl temporarily snaps. Shift slows movement");
        PanelTools::ContinueRow(4.f);
        if(ImGui::Button("Options")) ImGui::OpenPopup("Gizmo");
        ControlHelp::Describe("Adjust snapping and transform axes");
        if(ImGui::BeginPopup("Gizmo")){
            if(ImGui::Combo("Move snap",&m_snapTarget,"Grid\0Surface\0Vertex\0"))m_snap=true;
            ImGui::TextDisabled("Drag the centre handle to a surface or vertex.");
            ImGui::Checkbox(Shortcuts::Label("Local transform axes",Shortcuts::SpaceMode).c_str(),&m_local);
            ImGui::Checkbox("Handle at origin",&m_origin);
            ImGui::SliderFloat("Handle size",&m_size,.6f,2.f);
            ImGui::SliderFloat("Move step",&m_moveStep,.01f,5.f);
            ImGui::SliderFloat("Degrees",&m_angleStep,1.f,90.f);
            ImGui::SliderFloat("Scale step",&m_scaleStep,.01f,1.f);
            if(ImGui::Button("Reset snapping and axes")){
                m_snap=false;m_local=false;m_snapTarget=SnapTarget::Grid;
                m_moveStep=.5f;m_angleStep=15.f;m_scaleStep=.1f;
            }
            ImGui::TextDisabled("Steps and axes saved on exit. Target resets to Grid.");
            ImGui::EndPopup();
        }
    }else{ImGui::SameLine();ImGui::TextDisabled("Transform");}
    PanelTools::ContinueRow(2.f);
    if(PanelTools::Fold("Camera and shading",editorLayout.cameraTools)){
        PanelTools::ContinueRow(4.5f);
        m_frame=ImGui::Button((std::string(Shortcuts::Key(Shortcuts::Frame))+"  Frame").c_str());
        ControlHelp::Describe("Focus the camera on the selection",Shortcuts::Key(Shortcuts::Frame));
        PanelTools::ContinueRow(7.2f);
        ImGui::SetNextItemWidth(7.2f*ImGui::GetFontSize());
        ImGui::Combo("##view",&graphics->editorView,"Lit\0Unlit\0Normals\0Roughness\0Metallic\0Depth\0Wireframe\0Sun visibility\0Shadow cascades\0");
        PanelTools::ContinueRow(3.f);
        auto* activeInspector=Locator::GetEditorService()->GetUI<InspectorUI>();
        if(ImGui::Button(activeInspector->History().Isolated()?"Solo":"View")) ImGui::OpenPopup("Camera tools");
        if(ImGui::BeginPopup("Camera tools")){
            if(ImGui::MenuItem(activeInspector->History().Isolated()?"Exit isolation":"Isolate selection",Shortcuts::Key(Shortcuts::Isolate)))
                activeInspector->History().ToggleIsolation(activeInspector->Selection());
            ImGui::Checkbox(Shortcuts::Label("Game view",Shortcuts::GameView).c_str(),&graphics->gameView);
            ImGui::Checkbox("Ground grid",&m_grid);
            ImGui::SliderFloat("Fly speed",&MoveCameraCommand::speedFactor,.1f,8.f,"%.1fx");
            ImGui::TextDisabled("RMB + WASD   Fly   /   Wheel   Dolly");
            ImGui::TextDisabled("Alt + drag   Orbit selection   /   MMB   Pan");
            auto* eye=Locator::GetSceneManagerService()->GetActiveGameScene()->GetSceneCamera()->GetComponent<TransformComponent>();
            auto* lens=Locator::GetSceneCameraService();
            bool ortho=lens->OrthoHeight()>0;
            if(ImGui::Checkbox("Orthographic",&ortho))lens->SetOrthoHeight(ortho?16.f:0.f);
            auto* scene=Locator::GetSceneManagerService()->GetActiveGameScene();
            for(int i=0;i<=6;++i){
                if(i%3)ImGui::SameLine();
                if(ImGui::SmallButton(viewNames[i]))SetView(*scene,activeInspector->GetHighlightedCameraGameobject(),i);
            }
            for(int i=0;i<4;i++){
                auto& slot=m_slots[i];
                ImGui::PushID(i);
                ImGui::Text("Bookmark %d",i+1);ImGui::SameLine();
                if(ImGui::SmallButton("Store"))slot={eye->GetPosition(),eye->GetLocalRotationRadians(),true,lens->OrthoHeight()};
                ImGui::SameLine();ImGui::BeginDisabled(!slot.saved);
                if(ImGui::SmallButton("Recall")){eye->Translate(slot.position);eye->SetLocalRotation(slot.angles);lens->SetOrthoHeight(slot.ortho);}
                ImGui::EndDisabled();ImGui::PopID();
            }
            ImGui::EndPopup();
        }

    }else{ImGui::SameLine();ImGui::TextDisabled("Camera");}

    // Docked and floating viewports use the same letterboxed display.
    const auto available=ImGui::GetContentRegionAvail();
    const float width=(std::max)(1.f,(std::min)(available.x,available.y*16.f/9.f));
    const ImVec2 imageSize{width,width*9.f/16.f};
    const auto origin=ImGui::GetCursorPos();
    ImGui::SetCursorPos({origin.x+(available.x-imageSize.x)*.5f,origin.y+(available.y-imageSize.y)*.5f});

    // Display the image
	Graphics* pGraphics{ Locator::GetGraphicsService() };
	ID3D11ShaderResourceView* pSRV{ CameraTools::gameFrame && CameraTools::rendered ? pGraphics->GetShaderResourceView_Camera() : pGraphics->GetShaderResourceView_Game() };
	ImGui::Image(pSRV, imageSize);
    m_MouseInWindow=ImGui::IsItemHovered();
    const auto imageOrigin = ImGui::GetItemRectMin();
    if(ControlHelp::Smoke() && ImGui::GetFrameCount()>=140)
        Shelf::smokeTarget={imageOrigin.x+.62f*imageSize.x,imageOrigin.y+.55f*imageSize.y};

	// Drag Drop
	if(!graphics->gameView && ImGui::BeginDragDropTarget())
	{
		if(const auto* primitive=ImGui::AcceptDragDropPayload("VE_PRIMITIVE")){
            if(primitive->DataSize==sizeof(int)){
                const auto mouse=ImGui::GetMousePos();
                const int index=*static_cast<const int*>(primitive->Data);
                if(index>=0 && index<Blockout::Count)
                    Blockout::Create(Blockout::Shape(index),(mouse.x-imageOrigin.x)/imageSize.x,(mouse.y-imageOrigin.y)/imageSize.y);
            }
        }
        if(const ImGuiPayload * payload{ ImGui::AcceptDragDropPayload("CONTENT_BROWSER_ITEM") })
		{
			const wchar_t* path{ (const wchar_t*)payload->Data };

			const std::filesystem::path relativeFilePath{ path };
			const std::filesystem::path preRelativeFilePath{ "../Game/Assets/" };
			const std::filesystem::path fullPath{ preRelativeFilePath / relativeFilePath };

			if (_wcsicmp(fullPath.extension().c_str(),L".Vanaheim")!=0) {
                const auto cursor=ImGui::GetMousePos();
                const float u=(cursor.x-imageOrigin.x)/imageSize.x,v=(cursor.y-imageOrigin.y)/imageSize.y;
                auto ext=fullPath.extension();
                if(ext==".png" || ext==".jpg" || ext==".bmp" || ext==".dds" || ext==".tga"){
                    auto* obj=graphics->Pick(u,v);
                    auto* model=obj && !obj->locked?obj->GetComponent<ModelComponent>():nullptr;
                    auto* material=model?dynamic_cast<Material_Basic*>(model->GetMaterial()):nullptr;
                    if(material){
                        auto s=material->GetSurface();
                        if(SUCCEEDED(material->LoadPBRTextures(fullPath.generic_string(),s.metallicRoughness,s.normal)))
                            Locator::GetEditorService()->GetUI<InspectorUI>()->SetHighlightedGameObject(obj);
                    }
                }else if(ext==".glb" || ext==".gltf" || ext==".obj" || ext==".prefab")Shelf::Drop(fullPath,u,v);
            }
            else
            {
                OpenSceneCommand open;
                open.SetPath(fullPath);
                open.Execute();
            }
		}	

		ImGui::EndDragDropTarget();
	}

    if(!ImGui::IsMouseDown(0))m_axis=-1;
    const bool overCube=!graphics->gameView && Orientation(imageOrigin,imageSize);
    if(!overCube)Navigate(imageOrigin,imageSize);
    const bool painting=!graphics->gameView && !CameraTools::gameFrame &&
        Shelf::BrushViewport(imageOrigin,imageSize,m_MouseInWindow && !overCube && !m_box);
    bool cameraPicked=false;
    if(!painting && !graphics->gameView && !CameraTools::gameFrame){
        auto* selectionPanel=Locator::GetEditorService()->GetUI<InspectorUI>();
        cameraPicked=CameraTools::Draw(*Locator::GetSceneManagerService()->GetActiveGameScene(),
            *selectionPanel,imageOrigin,imageSize,m_MouseInWindow && !overCube && !ImGui::GetIO().KeyShift &&
            ImGui::IsMouseClicked(0) && !ImGui::IsMouseDown(1));
        DrawSelectedCollider(selectionPanel->GetHighlightedCameraGameobject(),
            Locator::GetSceneCameraService(),imageOrigin,imageSize);
    }
    if(!painting && m_MouseInWindow && !overCube && !graphics->gameView && !ImGui::IsMouseDown(0) && !ImGui::IsMouseDown(1)
        && !GetEnvironmentVariableA("VANAHEIM_SMOKE",nullptr,0)){
        static double next=0;
        static std::weak_ptr<int> life;
        static GameObject* hit=nullptr;
        if(ImGui::GetTime()>=next){
            auto mouse=ImGui::GetMousePos();
            hit=graphics->Pick((mouse.x-imageOrigin.x)/imageSize.x,(mouse.y-imageOrigin.y)/imageSize.y);
            life=hit?hit->Lifetime():std::weak_ptr<int>{};
            next=ImGui::GetTime()+.1;
        }
        if(!life.expired()){
            auto* painter=ImGui::GetWindowDrawList();
            const auto& title=hit->GetComponent<NameComponent>()->GetName();
            ImVec2 pos{imageOrigin.x+8,imageOrigin.y+imageSize.y-ImGui::GetFontSize()-14};
            painter->AddRectFilled(pos,{pos.x+ImGui::CalcTextSize(title.c_str()).x+16,pos.y+ImGui::GetFontSize()+8},IM_COL32(15,21,30,225),4);
            painter->AddText({pos.x+8,pos.y+4},ImGui::GetColorU32(ImGuiCol_CheckMark),title.c_str());
        }
    }
    if(!painting && m_MouseInWindow && ImGui::GetIO().KeyShift && ImGui::IsMouseClicked(0) && !graphics->gameView){
        m_box=true;m_corner=ImGui::GetMousePos();
    }
    if(m_box){
        auto cursor=ImGui::GetMousePos();
        ImVec2 a{(std::min)(cursor.x,m_corner.x),(std::min)(cursor.y,m_corner.y)};
        ImVec2 b{(std::max)(cursor.x,m_corner.x),(std::max)(cursor.y,m_corner.y)};
        auto* list=ImGui::GetWindowDrawList();
        list->AddRectFilled(a,b,IM_COL32(69,155,255,42));
        list->AddRect(a,b,IM_COL32(93,172,255,255));
        if(ImGui::IsKeyPressed(ImGuiKey_Escape,false))m_box=false;
        else if(!ImGui::IsMouseDown(0)){
            m_box=false;
            auto* panel=Locator::GetEditorService()->GetUI<InspectorUI>();
            auto hits=graphics->PickRect((a.x-imageOrigin.x)/imageSize.x,(a.y-imageOrigin.y)/imageSize.y,
                (b.x-imageOrigin.x)/imageSize.x,(b.y-imageOrigin.y)/imageSize.y);
            if(!ImGui::GetIO().KeyCtrl)panel->SetHighlightedGameObject(nullptr);
            for(auto* obj:hits)if(!panel->Selected(obj))panel->Select(obj,true);
        }
    }else if(!painting && !graphics->gameView && !CameraTools::gameFrame && !cameraPicked && !overCube) DrawHandles(imageOrigin,imageSize,ImGui::GetMousePos(),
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
            panel->History().Commit();
            const auto priorRevision=panel->History().RevisionId();
            const auto start=t->GetPosition();
            const auto pivot=m_center;
            auto* list=ImGui::GetWindowDrawList();
            list->PushClipRect({0,0},{0,0},true);
            DrawHandles(imageOrigin,imageSize,pivot,true,false,true);
            DrawHandles(imageOrigin,imageSize,{pivot.x+12,pivot.y},false,true,true);
            DrawHandles(imageOrigin,imageSize,{pivot.x+24,pivot.y},false,true,true);
            panel->History().Commit();
            const auto moved=t->GetPosition();
            bool valid=m_axis==3 && std::abs(moved.x-start.x)>.01f && panel->CanRestore(false);
            panel->Restore(false);
            valid=valid && t->GetPosition().x==start.x && panel->History().RevisionId()==priorRevision;
            panel->Restore(true);
            valid=valid && t->GetPosition().x==moved.x;
            panel->Restore(false);
            const auto eyeScale=t->GetScale();
            m_axis=-1;m_mode=2;
            DrawHandles(imageOrigin,imageSize,pivot,true,false,true);
            DrawHandles(imageOrigin,imageSize,{pivot.x+50,pivot.y},false,true,true);
            valid=valid && std::abs(t->GetScale().x-eyeScale.x*1.5f)<.001f;
            panel->Restore(false);
            m_axis=-1;m_mode=1;
            const auto angle=t->GetRotation(false).x;
            const float ring=.70f*m_size*(std::min)(60.f,(std::max)(34.f,imageSize.y*.125f));
            DrawHandles(imageOrigin,imageSize,{pivot.x+ring,pivot.y},true,false,true);
            DrawHandles(imageOrigin,imageSize,{pivot.x,pivot.y+ring},false,true,true);
            valid=valid && std::abs(t->GetRotation(false).x-angle-90.f)<.01f;
            panel->Restore(false);
            m_mode=0;
            list->PopClipRect();
            m_axis=-1;
            m_MouseInWindow=hovered;
            std::ofstream(valid?"smoke-drag.txt":"smoke-errors.txt",std::ios::app)<<"Viewport drag, rotate, scale, undo, redo: "<<valid<<std::endl;
        }
    }
    // Mouse check
	SceneCameraMovement* pSceneCameraMovement{ Locator::GetSceneManagerService()->GetActiveGameScene()->GetSceneCamera()->GetComponent<SceneCameraMovement>() };
	if (pSceneCameraMovement) pSceneCameraMovement->SetMouseInViewport(m_MouseInWindow && !(graphics->gameView && CameraTools::rendered));

    // Close window
	EndWindowBase();

	// Remove padding style
	ImGui::PopStyleVar();
}
 
bool ViewportUI::SetView(Scene& scene,GameObject* selection,int face)
{
    using namespace DirectX;
    auto* nav=scene.GetSceneCamera();
    const auto& objects=scene.GetObjects();
    if(face<0 || face>6 || !nav || Locator::GetGraphicsService()->gameView ||
        std::find(objects.begin(),objects.end(),nav)!=objects.end())return false;
    auto* eye=nav->GetComponent<TransformComponent>();
    auto* lens=nav->GetComponent<CameraComponent>();
    if(!eye || !lens || lens->activeInGame)return false;
    if(m_viewDocument.lock()!=scene.Contents().lock()){
        m_perspective={};
        m_viewDocument=scene.Contents();
    }
    if(face==6){
        if(lens->OrthoHeight()>0 && m_perspective.saved){
            eye->Translate(m_perspective.position);
            eye->SetLocalRotation(m_perspective.angles);
        }
        m_perspective={};
        lens->SetOrthoHeight(0);
    }else{
        if(lens->OrthoHeight()<=0)m_perspective={eye->GetPosition(),eye->GetLocalRotationRadians(),true,0};
        const float pitch[]={0,0,-90,90,0,0},yaw[]={90,-90,0,0,0,180};
        const auto facing=XMMatrixRotationRollPitchYaw(XMConvertToRadians(pitch[face]),XMConvertToRadians(yaw[face]),0);
        auto focus=XMVectorAdd(XMLoadFloat3(&eye->GetPosition()),XMVectorScale(XMLoadFloat3(&eye->GetForward()),15.f));
        if(selection && std::find(objects.begin(),objects.end(),selection)!=objects.end()){
            const auto world=selection->GetComponent<TransformComponent>()->WorldNow();
            focus=world.r[3];
            if(auto* model=selection->GetComponent<ModelComponent>())if(auto* mesh=model->GetMesh())
                focus=XMVector3TransformCoord(XMLoadFloat3(&mesh->Bounds().Center),world);
        }
        eye->Rotate(pitch[face],yaw[face],0);
        eye->Translate(XMVectorSubtract(focus,XMVectorScale(facing.r[2],15.f)));
        if(lens->OrthoHeight()<=0)lens->SetOrthoHeight(10.f);
    }
    nav->FixedUpdate(0.f);
    return true;
}

bool ViewportUI::Orientation(ImVec2 origin,ImVec2 size)
{
    using namespace DirectX;
    if(size.x<300 || size.y<170 || m_axis>=0 || m_box)return false;
    auto* eye=Locator::GetSceneManagerService()->GetActiveGameScene()->GetSceneCamera()->GetComponent<TransformComponent>();
    const float unit=(std::min)(17.f,ImGui::GetFontSize()*.96f);
    const ImVec2 center{origin.x+size.x-unit*3.3f,origin.y+unit*3.3f};
    const auto mouse=ImGui::GetMousePos();
    auto* d=ImGui::GetWindowDrawList();
    const float x=mouse.x-center.x,y=mouse.y-center.y;
    bool hover=m_MouseInWindow && x*x+y*y<unit*unit*9;
    d->AddCircleFilled(center,unit*2.85f,IM_COL32(13,20,30,176),48);
    auto r=eye->GetRotation(false);
    // Offset the view slightly so adjacent faces remain selectable on an axis.
    auto view=XMMatrixTranspose(XMMatrixRotationRollPitchYaw(XMConvertToRadians(r.x+24.f),XMConvertToRadians(r.y+32.f),0));
    XMFLOAT3 basis[3];
    for(int i=0;i<3;i++)XMStoreFloat3(&basis[i],view.r[i]);
    auto* scene=Locator::GetSceneManagerService()->GetActiveGameScene();
    auto* panel=Locator::GetEditorService()->GetUI<InspectorUI>();
    auto* lens=scene->GetSceneCamera()->GetComponent<CameraComponent>();
    const char* caption="Perspective";
    if(lens->OrthoHeight()>0){
        caption="Ortho";
        const auto dir=eye->GetForward();
        const float axes[]={dir.x,dir.y,dir.z};
        for(int i=0;i<3;i++)if(std::abs(axes[i])>.9999f)caption=viewNames[2*i+(axes[i]<0.f?1:0)];
    }
    const ImVec2 lo{center.x-3.1f*unit,center.y+2.9f*unit},hi{center.x+3.1f*unit,lo.y+ImGui::GetFontSize()+6};
    const bool reset=m_MouseInWindow && ImGui::IsMouseHoveringRect(lo,hi);
    d->AddRectFilled(lo,hi,reset?IM_COL32(29,102,148,255):IM_COL32(13,20,30,215),4);
    d->AddText({center.x-ImGui::CalcTextSize(caption).x*.5f,lo.y+3},IM_COL32_WHITE,caption);
    if(reset){
        ImGui::SetTooltip("Restore perspective");
        if(ImGui::IsMouseClicked(0))SetView(*scene,panel->GetHighlightedCameraGameobject(),6);
        return true;
    }
    const ImU32 colors[]={IM_COL32(141,65,68,255),IM_COL32(42,112,86,255),IM_COL32(48,94,153,255)};
    int target=-1;
    for(int i=0;i<3;i++){
        float sign=basis[i].z>0?-1.f:1.f;
        auto& u=basis[(i+1)%3];auto& v=basis[(i+2)%3];
        auto project=[&](float a,float b){
            return ImVec2(center.x+unit*(basis[i].x*sign+u.x*a+v.x*b),center.y-unit*(basis[i].y*sign+u.y*a+v.y*b));
        };
        auto mid=project(0,0);
        float det=u.x*v.y-u.y*v.x;
        if(std::abs(det)<.01f)continue;
        float dx=(mouse.x-mid.x)/unit,dy=(mid.y-mouse.y)/unit;
        bool hot=hover && std::abs((dx*v.y-dy*v.x)/det)<=1 && std::abs((dy*u.x-dx*u.y)/det)<=1;
        const int face=i*2+(sign>0?1:0);
        if(hot)target=face;
        auto a=project(-1,-1),b=project(-1,1),c=project(1,1),e=project(1,-1);
        d->AddQuadFilled(a,b,c,e,hot?IM_COL32(46,156,244,255):colors[i]);
        d->AddQuad(a,b,c,e,IM_COL32(211,228,255,190));
        if(std::abs(det)>.37f)d->AddText({mid.x-4,mid.y-ImGui::GetFontSize()*.5f},IM_COL32_WHITE,i==0?"X":i==1?"Y":"Z");
    }
    if(target>=0){
        ImGui::SetTooltip("%s orthographic   /   Right-click for %s",viewNames[target],viewNames[target^1]);
        if(ImGui::IsMouseClicked(0)||ImGui::IsMouseClicked(1)){
            if(ImGui::IsMouseClicked(1))target^=1;
            SetView(*scene,panel->GetHighlightedCameraGameobject(),target);
        }
    }
    return hover;
}

void ViewportUI::Navigate(ImVec2 origin,ImVec2 size)
{
    using namespace DirectX;
    auto* graphics=Locator::GetGraphicsService();
    auto* eye=Locator::GetSceneManagerService()->GetActiveGameScene()->GetSceneCamera()->GetComponent<TransformComponent>();
    auto* camera=Locator::GetSceneCameraService();
    auto* selected=Locator::GetEditorService()->GetUI<InspectorUI>()->GetHighlightedCameraGameobject();
    const auto& io=ImGui::GetIO();
    auto position=XMLoadFloat3(&eye->GetPosition());
    if(m_MouseInWindow && !io.WantTextInput && !ImGui::IsMouseDown(0) && Shortcuts::Hit(Shortcuts::GameView))
        graphics->gameView=!graphics->gameView;
    if(graphics->gameView && CameraTools::rendered)return;
    if(m_MouseInWindow && m_axis<0){
        auto& speed=MoveCameraCommand::speedFactor;
        if(io.MouseWheel!=0){
            if(ImGui::IsMouseDown(1))speed=(std::max)(.1f,(std::min)(8.f,speed*std::pow(1.25f,io.MouseWheel)));
            else if(camera->OrthoHeight()>0)camera->SetOrthoHeight((std::max)(.1f,(std::min)(1000.f,camera->OrthoHeight()*std::pow(.85f,io.MouseWheel))));
            else eye->Translate(XMVectorAdd(position,XMVectorScale(XMLoadFloat3(&eye->GetForward()),speed*io.MouseWheel)));
        }
        if(ImGui::IsMouseDragging(2)){
            auto delta=XMVectorAdd(XMVectorScale(XMLoadFloat3(&eye->GetRight()),-io.MouseDelta.x),
                                   XMVectorScale(XMLoadFloat3(&eye->GetUp()),io.MouseDelta.y));
            eye->Translate(XMVectorAdd(position,XMVectorScale(delta,.014f*speed)));
        }
        if(selected && io.KeyAlt && ImGui::IsMouseDragging(0) && m_axis<0){
            auto* t=selected->GetComponent<TransformComponent>();
            auto center=XMLoadFloat3(&t->GetWorldPosition());
            if(auto* model=selected->GetComponent<ModelComponent>())if(auto* mesh=model->GetMesh())
                center=XMVector3TransformCoord(XMLoadFloat3(&mesh->Bounds().Center),t->WorldNow());
            float distance=(std::max)(.15f,XMVectorGetX(XMVector3Length(XMVectorSubtract(position,center))));
            auto r=eye->GetRotation(false);
            float pitch=(std::max)(-89.f,(std::min)(89.f,r.x+.25f*io.MouseDelta.y));
            float yaw=std::remainder(r.y+.25f*io.MouseDelta.x,360.f);
            eye->Rotate(pitch,yaw,0.f);
            const auto dir=XMMatrixRotationRollPitchYaw(XMConvertToRadians(pitch),XMConvertToRadians(yaw),0.f);
            eye->Translate(XMVectorSubtract(center,XMVectorScale(dir.r[2],distance)));
        }
        if(ImGui::IsMouseDoubleClicked(0))m_frame=true;
    }
    if(!m_grid || graphics->gameView || !camera)return;
    const auto vp=XMLoadFloat4x4(&camera->GetViewProjection());
    auto* draw=ImGui::GetWindowDrawList();
    draw->PushClipRect(origin,{origin.x+size.x,origin.y+size.y},true);
    auto point=[&](float x,float z,ImVec2& result){
        XMFLOAT4 clip;XMStoreFloat4(&clip,XMVector4Transform(XMVectorSet(x,.03f,z,1),vp));
        if(clip.w<.15f || clip.z<0 || clip.z>clip.w)return false;
        result={origin.x+.5f*size.x*(1+clip.x/clip.w),origin.y+.5f*size.y*(1-clip.y/clip.w)};return true;
    };
    float step=std::abs(eye->GetPosition().y)>25.f?5.f:1.f;
    float x=std::floor(eye->GetPosition().x/step)*step,z=std::floor(eye->GetPosition().z/step)*step;
    for(int i=-24;i<=24;i++)for(int j=-24;j<24;j++){
        ImVec2 a,b;
        const float u=x+float(i)*step,v=z+float(j)*step;
        if(!point(u,v,a))continue;
        if(point(u+step,v,b))draw->AddLine(a,b,v==0?IM_COL32(241,86,69,185):IM_COL32(195,210,231,55));
        if(point(u,v+step,b))draw->AddLine(a,b,u==0?IM_COL32(74,164,255,200):IM_COL32(195,210,231,55));
    }
    draw->PopClipRect();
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
    if(m_axis>=0 && ImGui::IsKeyPressed(ImGuiKey_Escape,false)){
        if(m_recorded){
            auto& history=inspector->History();
            history.Commit();
            if(history.RevisionId()!=m_beforeDrag)inspector->Restore(false);
        }
        m_axis=-1;return;
    }
    const bool keys=(m_MouseInWindow || ImGui::IsWindowFocused()) && !io.WantTextInput &&
        !ImGui::IsMouseDown(1) && m_axis<0 && !io.KeyAlt && Shortcuts::capture<0 && Shortcuts::blocked!=ImGui::GetFrameCount();
    if(keys){
        if(Shortcuts::Hit(Shortcuts::SpaceMode)) m_local=!m_local;
        if(Shortcuts::Hit(Shortcuts::Move)) m_mode=0;
        if(Shortcuts::Hit(Shortcuts::Rotate)) m_mode=1;
        if(Shortcuts::Hit(Shortcuts::Scale)) m_mode=2;
        if(Shortcuts::Hit(Shortcuts::Frame)) m_frame=true;
        if(ImGui::IsKeyPressed(ImGuiKey_Escape,false)){ inspector->SetHighlightedGameObject(nullptr);return; }
    }
    auto pick=[&](){
        if(io.KeyAlt)return;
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
        if(camera->OrthoHeight()>0)camera->SetOrthoHeight(2.4f*radius);
        const float distance=1.2f*radius/(std::max)(.01f,std::sin(camera->GetFOV_Radians()*.5f));
        eye->Translate(XMVectorSubtract(XMLoadFloat3(&pos),XMVectorScale(XMLoadFloat3(&eye->GetForward()),distance)));
        camera->SetUpdateFlags(VIEW|VIEWINVERSE|VIEWPROJECTION|VIEWPROJECTIONINVERSE);
    }
    if(m_origin)pos=transform->GetWorldPosition();
    if(selected->customPivot)XMStoreFloat3(&pos,XMVector3TransformCoord(XMLoadFloat3(&selected->editorPivot),transform->WorldNow()));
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
    const float length=m_size*(std::min)(60.f,(std::max)(34.f,size.y*.125f));
    float best=49.f;
    int hover=-1;
    ImVec2 axis[3]{},units[3]{};
    for(int i=0;i<3;++i){
        if(m_mode==1){
            float radiusPx=length*(.70f+.24f*float(i));
            const float distance=std::abs(std::sqrt(dx*dx+dy*dy)-radiusPx);
            if(m_MouseInWindow && distance*distance<best){best=distance*distance;hover=i;}
            continue;
        }
        const auto dir=GizmoPose::Direction(*transform,i,m_local);
        if(m_axis<0)m_dirs[i]=dir;
        XMFLOAT3 end;
        XMStoreFloat3(&end,XMVectorAdd(XMLoadFloat3(&pos),XMVectorScale(XMLoadFloat3(&dir),.1f)));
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
    if(m_mode==0){
        for(int i=0;i<3;i++){
            int j=(i+1)%3;
            const auto u=axis[i],v=axis[j];
            float det=u.x*v.y-u.y*v.x;
            if(std::abs(det)<.26f)continue;
            auto at=[&](float a,float b){return ImVec2(center.x+length*(a*u.x+b*v.x),center.y+length*(a*u.y+b*v.y));};
            float a=(dx*v.y-dy*v.x)/(det*length),b=(dy*u.x-dx*u.y)/(det*length);
            if(m_MouseInWindow && a>.24f && b>.24f && a<.53f && b<.53f && dx*dx+dy*dy>64)hover=4+i;
            auto c=(hover==4+i || m_axis==4+i)?IM_COL32(255,215,56,210):(colors[(i+2)%3]&0x00ffffff)|0x77000000;
            draw->AddQuadFilled(at(.24f,.24f),at(.53f,.24f),at(.53f,.53f),at(.24f,.53f),c);
        }
    }
    if(m_MouseInWindow && dx*dx+dy*dy<49 && m_mode!=1) hover=3;
    if(click){
        if(hover<0){draw->PopClipRect();pick();return;}
        m_axis=hover;m_dragTarget=selected;m_start=mouse;m_recorded=false;
        m_copyDrag=io.KeyAlt && m_mode==0;
        inspector->History().Commit();
        m_beforeDrag=inspector->History().RevisionId();
        m_press.Read(*transform);
        m_anchor=pos;
        m_pivot=center;
        if(hover>=4){
            const int i=hover-4,j=(i+1)%3;
            auto u=axis[i],v=axis[j];
            float det=u.x*v.y-u.y*v.x;
            float a=(units[i].x*u.x+units[i].y*u.y)/det,b=(units[j].x*v.x+units[j].y*v.y)/det;
            m_unitsPerPixel={v.y*a,-v.x*a};m_second={-u.y*b,u.x*b};
        }else if(hover<3) m_unitsPerPixel=m_mode==0?units[hover]:axis[hover];
        else {
            const float depth=XMVectorGetW(XMVector3Transform(XMLoadFloat3(&pos),vp));
            m_unitsPerPixel={camera->OrthoHeight()>0?camera->OrthoHeight()/size.y:2*depth*std::tan(camera->GetFOV_Radians()*.5f)/size.y,0.f};
        }
    }
    const int active=m_axis>=0?m_axis:hover;
    const ImVec2 badge{origin.x+8,origin.y+8};
    draw->AddRectFilled(badge,{badge.x+114,badge.y+22},IM_COL32(13,22,32,220),4.f);
    draw->AddText({badge.x+6,badge.y+3},IM_COL32(138,208,255,255),m_local?"Local":"World");
    draw->AddText({badge.x+56,badge.y+3},IM_COL32_WHITE,m_mode==0?"Move":m_mode==1?"Rotate":"Scale");
    if(active>=0) ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeAll);
    for(int i=0;i<3;++i){
        if(m_mode==1){
            const float r=length*(.70f+.24f*float(i));
            draw->AddCircle(center,r,i==active?IM_COL32(255,220,72,255):colors[i],80,i==active?4.f:2.f);
            draw->AddText({center.x+r,center.y-6},colors[i],labels[i]);
            continue;
        }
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
    if(m_snap || io.KeyCtrl){
        const char* target=m_mode==1?"Angle":m_mode==2?"Scale step":
            m_snapTarget==SnapTarget::Surface?"Surface":m_snapTarget==SnapTarget::Vertex?"Vertex":"Grid";
        const ImVec2 at{badge.x,badge.y+24};
        draw->AddRectFilled(at,{at.x+114,at.y+22},IM_COL32(13,22,32,220),4.f);
        draw->AddText({at.x+6,at.y+3},IM_COL32(255,211,108,255),target);
    }
    draw->AddCircleFilled(center,6,active==3?IM_COL32(255,220,72,255):IM_COL32_WHITE);
    draw->PopClipRect();
    if(m_axis<0 || !dragging) return;
    if(!m_recorded){
        if(m_copyDrag){
            auto* scene=Locator::GetSceneManagerService()->GetActiveGameScene();
            auto* copy=SceneSerializer{}.DuplicateBranch(*scene,selected);
            if(!copy){m_axis=-1;return;}
            inspector->SetHighlightedGameObject(copy);
            selected=copy;transform=copy->GetComponent<TransformComponent>();m_dragTarget=copy;
            inspector->History().Label("Duplicate and move");
        }else inspector->RecordTransform();
        m_recorded=true;
    }
    const float precision=io.KeyShift?.1f:1.f;
    const float mx=(mouse.x-m_start.x)*precision,my=(mouse.y-m_start.y)*precision;
    const bool snapping=m_snap || io.KeyCtrl;
    auto snap=[&](float v,float step){return snapping?Blockout::Snap(v,step):v;};
    auto moveStep=[&](float v){return m_local && m_axis!=3?snap(v,m_moveStep):v;};
    const float delta=mx*m_unitsPerPixel.x+my*m_unitsPerPixel.y;
    bool applied=false;
    if(m_mode==0){
        XMVECTOR offset;
        if(m_axis==3){
            offset=XMVectorAdd(XMVectorScale(XMLoadFloat3(&eye->GetRight()),moveStep(mx*m_unitsPerPixel.x)),
                XMVectorScale(XMLoadFloat3(&eye->GetUp()),moveStep(-my*m_unitsPerPixel.x)));
        }else{
            int i=m_axis>=4?m_axis-4:m_axis;
            offset=XMVectorScale(XMLoadFloat3(&m_dirs[i]),moveStep(delta));
            if(m_axis>=4)offset=XMVectorAdd(offset,XMVectorScale(XMLoadFloat3(&m_dirs[(i+1)%3]),moveStep(mx*m_second.x+my*m_second.y)));
        }
        XMFLOAT3 movement;
        XMStoreFloat3(&movement,offset);
        if(snapping && m_axis==3 && m_snapTarget!=SnapTarget::Grid){
            const float u=(mouse.x-origin.x)/size.x,v=(mouse.y-origin.y)/size.y;
            if(u<0 || v<0 || u>=1 || v>=1)return;
            XMVECTOR start,ray;
            SnapTarget::Ray(*camera,eye->GetPosition(),u,v,start,ray);
            XMFLOAT3 hit;
            const auto* scene=Locator::GetSceneManagerService()->GetActiveGameScene();
            if(!SnapTarget::Closest(*scene,*inspector,start,ray,m_snapTarget==SnapTarget::Vertex,hit)){
                ImGui::SetTooltip("No visible mesh target under the pointer");
                return;
            }
            XMStoreFloat3(&movement,XMVectorSubtract(XMLoadFloat3(&hit),XMLoadFloat3(&m_anchor)));
            ImVec2 pixel;
            if(project(hit,pixel))draw->AddCircle(pixel,7.f,IM_COL32(255,223,105,255),20,2.f);
        }else if(snapping && (!m_local || m_axis==3)){
            movement=SnapTarget::GridOffset(m_anchor,movement,m_moveStep,m_axis);
        }
        applied=m_press.Move(*inspector,*selected,movement);
    }else if(m_mode==1){
        const auto start=std::atan2(m_start.y-m_pivot.y,m_start.x-m_pivot.x);
        const auto angle=std::atan2(mouse.y-m_pivot.y,mouse.x-m_pivot.x)-start;
        const float degrees=snap(XMConvertToDegrees(std::remainder(angle,XM_2PI))*precision,m_angleStep);
        applied=m_press.Apply(*selected,true,m_axis,m_local,XMConvertToRadians(degrees));
    }else{
        const float factor=(std::max)(.01f,1.f+snap((m_axis==3?mx-my:delta)*.01f,m_scaleStep));
        applied=m_press.Apply(*selected,false,m_axis,m_local,factor);
    }
    if(!applied){
        ImGui::SetTooltip("This transform requires shear or a singular basis. Try local axes or uniform scale.");
        return;
    }
    if(m_mode!=0 && selected->customPivot){
        auto deltaWorld=XMVectorSubtract(XMLoadFloat3(&m_anchor),
            XMVector3TransformCoord(XMLoadFloat3(&selected->editorPivot),transform->WorldNow()));
        if(auto* parent=selected->Parent()){
            const auto basis=parent->GetComponent<TransformComponent>()->WorldNow();
            if(std::abs(XMVectorGetX(XMMatrixDeterminant(basis)))<1.e-8f)return;
            deltaWorld=XMVector3TransformNormal(deltaWorld,XMMatrixInverse(nullptr,basis));
        }
        transform->Translate(XMVectorAdd(XMLoadFloat3(&transform->GetPosition()),deltaWorld));
    }
    if(!GetEnvironmentVariableA("VANAHEIM_SMOKE",nullptr,0)){
        const auto r=transform->GetRotation(false);
        const auto value=m_mode==0?transform->GetPosition():m_mode==1?XMFLOAT3{r.x,r.y,r.z}:transform->GetScale();
        ImGui::SetTooltip("%s   %.2f   %.2f   %.2f",m_mode==0?"Move":m_mode==1?"Rotate":"Scale",value.x,value.y,value.z);
    }
}

// Exercise the same drag math in both spaces before the editor renders each frame.
void ViewportUI::SmokeGizmos(int frame,Scene& scene,InspectorUI& panel) try {
    using namespace DirectX;
    if(frame<43 || frame>48)return;
    auto require=[](bool pass,const char* why){if(!pass)throw std::runtime_error(why);};
    auto& h=panel.History();
    h.show=false;
    auto* obj=scene.GetObjectByName("Low cover");
    require(obj && !obj->Parent(),"missing cover");
    panel.SetHighlightedGameObject(obj);
    m_mode=(frame-43)%3;
    m_local=frame>=46;
    m_axis=-1;
    auto* t=obj->GetComponent<TransformComponent>();
    t->Translate(-1,.5f,-1);
    t->Rotate(0,90,0);
    t->Scale(2,1,.65f);
    h.Commit();
    const auto revision=h.RevisionId();
    GizmoPose pose;
    pose.Read(*t);
    const auto before=t->WorldNow();
    const auto turn=XMMatrixRotationX(XM_PIDIV4);
    auto expected=before;
    if(m_mode==0){
        const auto axis=GizmoPose::Direction(*t,0,m_local);
        require(pose.Move(panel,*obj,axis),"move");
        expected.r[3]=XMVectorAdd(before.r[3],m_local?XMVectorSet(0,0,-1,0):XMVectorSet(1,0,0,0));
    }else if(m_mode==1){
        require(pose.Apply(*obj,true,0,m_local,XM_PIDIV4),"rotate");
        expected=m_local?XMMatrixScaling(2,1,.65f)*turn*XMMatrixRotationY(XM_PIDIV2):before*turn;
        expected.r[3]=before.r[3];
    }else{
        require(pose.Apply(*obj,false,0,m_local,1.5f),"scale");
        const int row=m_local?0:2;
        expected.r[row]=XMVectorScale(expected.r[row],1.5f);
    }
    auto same=[](const XMMATRIX& a,const XMMATRIX& b){
        for(int i=0;i<4;i++)if(!XMVector4NearEqual(a.r[i],b.r[i],XMVectorReplicate(.0005f)))return false;
        return true;
    };
    require(same(t->WorldNow(),expected),"axis mismatch");
    h.Commit();
    h.Restore(false);
    require(h.RevisionId()==revision && same(t->WorldNow(),before) && panel.Selected(obj),"undo or selection");
    h.Restore(true);
    require(same(t->WorldNow(),expected) && panel.Selected(obj),"redo or selection");
    obj->FixedUpdate(0.f);
    if(frame==48){
        SceneSerializer io;
        const auto id=obj->ObjectId();
        require(io.Serialize("smoke-gizmo.Vanaheim",&scene) && io.Deserialize("smoke-gizmo.Vanaheim",&scene,&panel),"reload");
        h.Bind(&scene);
        obj=scene.GetObjectByName("Low cover");
        require(obj && obj->ObjectId()==id && same(obj->GetComponent<TransformComponent>()->WorldNow(),expected),"persisted transform");
        panel.SetHighlightedGameObject(obj);
        std::ofstream("smoke-qol01.txt")<<"VE-QOL-01 move rotate scale in local and world space, selection, undo, redo and reload passed\n";
    }
}catch(const std::exception& ex){
    std::ofstream("smoke-errors.txt",std::ios::app)<<"VE-QOL-01 frame "<<frame<<" "<<ex.what()<<std::endl;
}

void ViewportUI::SmokeSnap(int frame,Scene& scene,InspectorUI& panel) try {
    using namespace DirectX;
    if(frame<49 || frame>52)return;
    auto require=[](bool pass,const char* why){if(!pass)throw std::runtime_error(why);};
    auto* obj=scene.GetObjectByName("Low cover");
    require(obj && scene.GetObjectByName("East screen"),"missing snap objects");
    panel.SetHighlightedGameObject(obj);
    auto* t=obj->GetComponent<TransformComponent>();
    m_local=false;m_snap=true;m_grid=true;
    m_mode=frame==50?1:0;
    m_snapTarget=frame<51?SnapTarget::Grid:frame==51?SnapTarget::Surface:SnapTarget::Vertex;
    m_angleStep=15.f;m_moveStep=.5f;
    t->Translate(-1.13f,.61f,-1.43f);t->Scale(1,1,1);t->Rotate(0,0,0);
    if(frame>=51)t->Translate(2.95f,1.9f,-3); // The dragged object occludes the target.
    auto& h=panel.History();
    h.Commit();
    const auto revision=h.RevisionId();
    GizmoPose press;
    press.Read(*t);
    XMFLOAT3 expected{};
    if(frame==50){
        const float turn=Blockout::Snap(38.f,m_angleStep);
        require(press.Apply(*obj,true,1,false,XMConvertToRadians(turn)) &&
            std::abs(t->GetRotation(false).y-45.f)<.001f,"angle");
    }else{
        XMFLOAT3 delta;
        if(frame==49){
            delta=SnapTarget::GridOffset(press.position,{.82f,.47f,-.2f},m_moveStep,3);
            expected={-.5f,1.f,-1.5f};
            const auto one=SnapTarget::GridOffset(press.position,{.82f,.47f,-.2f},m_moveStep,0);
            require(one.y==0 && one.z==0,"grid moved a constrained axis");
        }else{
            // Front of the scaled East screen. The front top right corner
            // lies at (3.025, 2.2, -1), distinct from the face intersection.
            const auto start=XMVectorSet(2.95f,1.9f,-8,1);
            const auto ray=XMVectorSet(0,0,1,0);
            XMFLOAT3 hit;
            require(SnapTarget::Closest(scene,panel,start,ray,frame==52,hit),"missing triangle");
            expected=frame==51?XMFLOAT3{2.95f,1.9f,-1}:XMFLOAT3{3.025f,2.2f,-1};
            XMStoreFloat3(&delta,XMVectorSubtract(XMLoadFloat3(&hit),XMLoadFloat3(&press.position)));
        }
        require(press.Move(panel,*obj,delta) &&
            XMVector3NearEqual(XMLoadFloat3(&t->GetPosition()),XMLoadFloat3(&expected),XMVectorReplicate(.001f)),"alignment");
    }
    const auto after=t->WorldNow();
    h.Commit();h.Restore(false);
    require(h.RevisionId()==revision && t->GetPosition().x==press.position.x,"undo");
    h.Restore(true);
    for(int i=0;i<4;i++)require(XMVector4NearEqual(t->WorldNow().r[i],after.r[i],XMVectorReplicate(.001f)),"redo");
    obj->FixedUpdate(0.f);
    if(frame==52)std::ofstream("smoke-qol02.txt")<<"VE-QOL-02 grid, angle, triangle surface, nearest vertex and history passed\n";
}catch(const std::exception& ex){
    std::ofstream("smoke-errors.txt",std::ios::app)<<"VE-QOL-02 frame "<<frame<<" "<<ex.what()<<std::endl;
}

void ViewportUI::SmokeViews(int frame,Scene& scene,InspectorUI& panel) try {
    using namespace DirectX;
    if(frame<53 || frame>59)return;
    const int face=frame-53;
    auto require=[](bool pass,const char* why){if(!pass)throw std::runtime_error(why);};
    auto* nav=scene.GetSceneCamera();
    auto* eye=nav->GetComponent<TransformComponent>();
    auto* lens=nav->GetComponent<CameraComponent>();
    if(frame==53){
        m_grid=m_snap=false;
        panel.SetHighlightedGameObject(nullptr);
        scene.AddCamera();
        auto* shot=scene.GetObjects().back();
        shot->hidden=true;
        shot->GetComponent<TransformComponent>()->Translate(-2,3,-4);
        shot->GetComponent<TransformComponent>()->Rotate(10,25,0);
        shot->GetComponent<CameraComponent>()->SetFOV(.94f);
        CameraTools::Activate(scene,shot);
        shot->FixedUpdate(0.f);
        eye->Translate(0,5,-12);eye->Rotate(19,0,0);
        lens->SetOrthoHeight(0);
        nav->FixedUpdate(0.f);
        panel.History().Commit();
    }
    auto* shot=CameraTools::Active(scene);
    require(shot && shot!=nav,"missing game camera");
    auto* game=shot->GetComponent<CameraComponent>();
    const auto world=shot->GetComponent<TransformComponent>()->WorldNow();
    const auto revision=panel.History().RevisionId();
    require(SetView(scene,nullptr,face),"navigation rejected");
    panel.History().Commit();
    require(revision==panel.History().RevisionId() && shot==CameraTools::Active(scene) &&
        game->GetFOV_Radians()==.94f && game->OrthoHeight()==0,"game lens or history changed");
    for(int i=0;i<4;i++)require(XMVector4Equal(world.r[i],shot->GetComponent<TransformComponent>()->WorldNow().r[i]),"game camera moved");
    const auto view=XMLoadFloat4x4(&lens->GetViewProjection());
    require(!XMMatrixIsNaN(view) && !XMMatrixIsInfinite(view),"invalid view");
    if(face<6){
        const XMFLOAT3 normals[]={{1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1}};
        require(lens->OrthoHeight()>0 && lens->GetProjection()._44==1.f &&
            XMVector3NearEqual(XMLoadFloat3(&eye->GetForward()),XMLoadFloat3(&normals[face]),XMVectorReplicate(.001f)),"axis or projection mismatch");
    }else{
        const XMFLOAT3 original{0,5,-12};
        require(lens->OrthoHeight()==0 && lens->GetProjection()._44==0.f &&
            XMVector3Equal(XMLoadFloat3(&eye->GetPosition()),XMLoadFloat3(&original)) &&
            std::abs(eye->GetRotation(false).x-19.f)<.001f,"perspective not restored");
        std::ofstream("smoke-qol04.txt")<<"VE-QOL-04 six orthographic directions, perspective restore and unchanged game camera passed\n";
    }
}catch(const std::exception& ex){
    std::ofstream("smoke-errors.txt",std::ios::app)<<"VE-QOL-04 frame "<<frame<<" "<<ex.what()<<std::endl;
}
