#include "VanirPCH.h"
#include "PrefabPanel.h"
#include "Blockout.h"
#include "ExampleScenes.h"
#include "ControlHelp.h"
#include "MenubarUI.h"
#include "EditorHistory.h"
#include "ObjectCreation.h"
#include "EditorSession.h"
#include "ColliderPreview.h"
#include "LightPreview.h"
#include "SceneDiagnostics.h"

#include "SceneSerializer.h"
#include "Graphics.h"
#include "Scene.h"
#include "Vanir.h"
#include "CreateNewSceneCommand.h"
#include "SaveSceneCommand.h"
#include "OpenSceneCommand.h"

MenubarUI::MenubarUI()
		  : UI("MenubarUI")
          , m_pCreateNewSceneCommand(nullptr)
          , m_pSaveSceneCommand(nullptr)
          , m_pOpenSceneCommand(nullptr)
{}
MenubarUI::~MenubarUI()
{
    delete m_pCreateNewSceneCommand;
    delete m_pSaveSceneCommand;
    delete m_pOpenSceneCommand;
}

void MenubarUI::Initialize(const Vanir& /*vEditor*/)
{}
void MenubarUI::Update()
{}
void MenubarUI::FixedUpdate()
{}
void MenubarUI::ShowWindow()
{}

void MenubarUI::Render(const bool useCustomTitleBar)
{
	if (useCustomTitleBar)
	{
		const ImRect menuBarRect = { ImGui::GetCursorPos(), { ImGui::GetContentRegionAvail().x + ImGui::GetCursorScreenPos().x, ImGui::GetFrameHeightWithSpacing() } };

		ImGui::BeginGroup();
		if (BeginMenuBar(menuBarRect))
		{
            MenuButtons();
		}

		EndMenuBar();
		ImGui::EndGroup();

	}
	else
	{
		if (ImGui::BeginMenuBar())
		{
            MenuButtons();
			ImGui::EndMenuBar();
		}
	}
}

bool MenubarUI::BeginMenuBar(const ImRect& barRectangle)
{
	ImGuiWindow* window = ImGui::GetCurrentWindow();
	if (window->SkipItems)
		return false;
	/*if (!(window->Flags & ImGuiWindowFlags_MenuBar))
		return false;*/

	IM_ASSERT(!window->DC.MenuBarAppending);
	ImGui::BeginGroup(); // Backup position on layer 0 // FIXME: Misleading to use a group for that backup/restore
	ImGui::PushID("##menubar");

	const ImVec2 padding = window->WindowPadding;

	// We don't clip with current window clipping rectangle as it is already set to the area below. However we clip with window full rect.
	// We remove 1 worth of rounding to Max.x to that text in long menus and small windows don't tend to display over the lower-right rounded area, which looks particularly glitchy.
	ImRect bar_rect{};
	ImRect result = barRectangle;
	result.Min.x += 0;
	result.Min.y += padding.y;
	result.Max.x += 0;
	result.Max.y += padding.y;
	bar_rect = result;
	ImRect clip_rect(IM_ROUND(ImMax(window->Pos.x, bar_rect.Min.x + window->WindowBorderSize + window->Pos.x - 10.0f)), IM_ROUND(bar_rect.Min.y + window->WindowBorderSize + window->Pos.y),
		IM_ROUND(ImMax(bar_rect.Min.x + window->Pos.x, bar_rect.Max.x - ImMax(window->WindowRounding, window->WindowBorderSize))), IM_ROUND(bar_rect.Max.y + window->Pos.y));

	clip_rect.ClipWith(window->OuterRectClipped);
	ImGui::PushClipRect(clip_rect.Min, clip_rect.Max, false);

	// We overwrite CursorMaxPos because BeginGroup sets it to CursorPos (essentially the .EmitItem hack in EndMenuBar() would need something analogous here, maybe a BeginGroupEx() with flags).
	window->DC.CursorPos = window->DC.CursorMaxPos = ImVec2(bar_rect.Min.x + window->Pos.x, bar_rect.Min.y + window->Pos.y);
	window->DC.LayoutType = ImGuiLayoutType_Horizontal;
	window->DC.NavLayerCurrent = ImGuiNavLayer_Menu;
	window->DC.MenuBarAppending = true;
	ImGui::AlignTextToFramePadding();

	return true;
}
bool MenubarUI::Toolbar()
{
    auto* inspector=Locator::GetEditorService()->GetUI<InspectorUI>();
    auto* scene=Locator::GetSceneManagerService()->GetActiveGameScene();
    if(ControlHelp::Small("New","Create a blank scene",Shortcuts::Key(Shortcuts::NewScene)) || Shortcuts::Hit(Shortcuts::NewScene))m_pCreateNewSceneCommand->Execute();
    ImGui::SameLine();
    if(ControlHelp::Small("Open","Open a scene from disk",Shortcuts::Key(Shortcuts::OpenScene)) || Shortcuts::Hit(Shortcuts::OpenScene))m_pOpenSceneCommand->Execute();
    ImGui::SameLine();
    if(ControlHelp::Small(inspector->History().Dirty()?"Save *":"Save","Save the current scene",Shortcuts::Key(Shortcuts::SaveScene)) || Shortcuts::Hit(Shortcuts::SaveScene))m_pSaveSceneCommand->Execute();
    ImGui::SameLine(0,16);
    if(ControlHelp::Small(Shortcuts::Label("Play",Shortcuts::Play).c_str(),"Run a temporary copy of the scene",Shortcuts::Key(Shortcuts::Play)) ||
       Shortcuts::Hit(Shortcuts::Play))Locator::GetEditorService()->RequestPlay();
    ImGui::SameLine(0,16);
    if(ControlHelp::Small("+ Add","Create an object, primitive, camera or light"))ImGui::OpenPopup("Place");
    if(ControlHelp::Smoke() && ImGui::GetFrameCount()==13)ImGui::OpenPopup("Place");
    if(ControlHelp::Smoke() && ImGui::IsPopupOpen("Place")){
        ImGui::SetNextWindowPos({235,94});
        ImGui::SetNextWindowSize({220,0});
    }
    if(ImGui::BeginPopup("Place")){
        if(ControlHelp::Smoke() && ImGui::GetFrameCount()==16)ImGui::CloseCurrentPopup();
        if(scene)ObjectCreation::Draw(*scene,*inspector,ControlHelp::Smoke() && ImGui::GetFrameCount()==14?"toolbar":nullptr);
        ImGui::EndPopup();
    }
    ImGui::SameLine();
    auto* obj=inspector->GetHighlightedCameraGameobject();
    ImGui::BeginDisabled(!obj);
    if(ControlHelp::Small("Duplicate","Copy the selected branch",nullptr,"Select an object first.")){
        if(auto* copy=SceneSerializer{}.DuplicateBranch(*scene,obj))inspector->SetHighlightedGameObject(copy);
    }
    ImGui::EndDisabled();
    for(int i=0;i<2;++i){
        ImGui::SameLine();
        ImGui::BeginDisabled(!inspector->CanRestore(i!=0));
        if(ControlHelp::Small(i?"Redo":"Undo",i?"Reapply the last undone change":"Undo the last edit",i?Shortcuts::Key(Shortcuts::Redo):Shortcuts::Key(Shortcuts::Undo),i?"No changes to redo.":"No changes to undo."))inspector->Restore(i!=0);
        ImGui::EndDisabled();
    }
    if(Shortcuts::Hit(Shortcuts::Undo))inspector->Restore(false);
    if(Shortcuts::Hit(Shortcuts::Redo))inspector->Restore(true);
    ImGui::SameLine(0,16);
    if(ControlHelp::Small("History","Inspect the scene edit history",Shortcuts::Key(Shortcuts::History)))inspector->History().show=true;
    ImGui::SameLine();
    if(ControlHelp::Small("Recovery","Manage autosaves and recovery copies"))EditorSession::Get().settings=true;
    ImGui::SameLine();
    bool reset=ControlHelp::Small("Reset layout","Restore the default panel layout",Shortcuts::Key(Shortcuts::ResetLayout));
    ImGui::SameLine(0,16);
    const bool shortcut=Shortcuts::Hit(Shortcuts::Palette);
    const int frame=ImGui::GetFrameCount();
    const bool probe=ControlHelp::Smoke() && frame>=69 && frame<=74;
    const bool addProbe=ControlHelp::Smoke() && frame>=137 && frame<=139;
    const bool demo=GetEnvironmentVariableA("VANAHEIM_SMOKE",nullptr,0) && (ImGui::GetFrameCount()==4 || ImGui::GetFrameCount()==5);
    if(ControlHelp::Small(Shortcuts::Label("Commands",Shortcuts::Palette).c_str(),"Find and run an editor command",Shortcuts::Key(Shortcuts::Palette)) || shortcut || (demo && frame==4) || (probe && frame==69) || (addProbe && frame==137))ImGui::OpenPopup("Command palette");
    const auto* screen=ImGui::GetMainViewport();
    ImGui::SetNextWindowPos({screen->Pos.x+screen->Size.x*.5f,screen->Pos.y+screen->Size.y*.19f},ImGuiCond_Appearing,{.5f,0});
    ImGui::SetNextWindowSize({ImGui::GetFontSize()*27,ImGui::GetFontSize()*20});
    if(ImGui::BeginPopup("Command palette")){
        static ImGuiTextFilter query;
        if(ImGui::IsWindowAppearing()){query.Clear();if(!probe && !addProbe)ImGui::SetKeyboardFocusHere();}
        if(probe){
            const char* filter=frame==69?"":frame<=71?"DuPlicate":frame==72?"unmatched-999":"history";
            strcpy_s(query.InputBuf,filter);
            query.Build();
        }
        if(addProbe){strcpy_s(query.InputBuf,"Add    /");query.Build();}
        if(GetEnvironmentVariableA("VANAHEIM_SMOKE",nullptr,0) && !demo && !probe && !addProbe)ImGui::CloseCurrentPopup();
        if(addProbe && frame==139)ImGui::CloseCurrentPopup();
        ImGui::TextDisabled("COMMANDS     /     ENTER TO RUN     ESC TO CLOSE");
        ImGui::SetNextItemWidth(-1);
        if(ImGui::InputTextWithHint("##find","Search commands...",query.InputBuf,sizeof(query.InputBuf),(probe || addProbe)?ImGuiInputTextFlags_ReadOnly:0))query.Build();
        ImGui::Separator();
        bool matched=false,available=false,executed=false,explained=false;
        const bool enter=ImGui::IsKeyPressed(ImGuiKey_Enter,false);
        auto action=[&](const char* title,auto run,const char* reason=nullptr){
            if(!query.PassFilter(title))return;
            matched=true;
            if(reason){
                ImGui::BeginDisabled();
                ImGui::Selectable(title,false);
                ImGui::EndDisabled();
                ImGui::TextColored({1.f,.77f,.44f,1.f},"  %s",reason);
                explained=explained || ImGui::IsItemVisible();
                return;
            }
            if((ImGui::Selectable(title,!available) || (!available && enter)) && !executed){
                executed=true;
                ImGui::CloseCurrentPopup();
                run();
            }
            available=true;
        };
        action(Shortcuts::Label("Scene    /    Play",Shortcuts::Play).c_str(),[]{Locator::GetEditorService()->RequestPlay();});
        action("Edit    /    Keyboard shortcuts",[]{Shortcuts::open=true;});
        action("Edit    /    History",[&]{inspector->History().show=true;});
        action("Editor    /    Recovery and preferences",[]{EditorSession::Get().settings=true;});
        action("Scene    /    Save as...",[]{EditorSession::Get().Save(true);});
        action("Scene    /    Example Scenes",[]{Examples::open=true;});
        int addVisible=0;
        for(const auto& entry:ObjectCreation::entries){
            const auto title=std::string("Add    /    ")+entry.label;
            const bool matches=query.PassFilter(title.c_str());
            action(title.c_str(),[&]{ObjectCreation::Execute(*scene,*inspector,entry);},scene?nullptr:"Open a scene first.");
            if(matches && ObjectCreation::Visible())++addVisible;
        }
        if(addProbe && frame==138)ObjectCreation::Report("command-palette",addVisible);
        const char* selectReason=obj?nullptr:"Select an object first.";
        if(inspector->History().Isolated())action("Selection    /    Show all",[&]{inspector->History().ClearIsolation();});
        else action("Selection    /    Isolate",[&]{inspector->History().ToggleIsolation(inspector->Selection());},selectReason);
        action("Selection    /    Duplicate branch",[&]{
            if(auto* copy=SceneSerializer{}.DuplicateBranch(*scene,obj))inspector->SetHighlightedGameObject(copy);
        },selectReason);
        const char* detachReason=selectReason;
        if(obj){
            bool hasParent=false;
            for(auto* item:inspector->Selection()){
                if(item->locked){detachReason="Unlock the selected objects first.";break;}
                if(item->Parent())hasParent=true;
            }
            if(!detachReason && !hasParent)detachReason="Select a child object first.";
        }
        action("Selection    /    Detach from parent",[&]{inspector->Attach(nullptr);},detachReason);
        action("Window    /    Prefabs",[]{PrefabPanel::open=true;});
        action("Window    /    Reset layout",[&]{reset=true;});
        action("View    /    Toggle game view",[]{auto* g=Locator::GetGraphicsService();g->gameView=!g->gameView;});
        action("View    /    Wireframe",[]{Locator::GetGraphicsService()->editorView=6;});
        action("View    /    Lit",[]{Locator::GetGraphicsService()->editorView=0;});
        if(!matched)ImGui::TextDisabled("No matching commands");
        if(probe){
            const bool ok=frame==69 || (frame<=71 ? matched && explained && !available && !executed && (frame!=71 || enter) :
                frame==72 ? !matched && !executed : available && !explained &&
                (frame==73 ? !executed : executed && enter && inspector->History().show));
            std::ofstream(ok?"smoke-qol12.txt":"smoke-errors.txt",std::ios::app)
                <<"VE-QOL-12 "<<frame<<" query="<<query.InputBuf<<" explained="<<explained
                <<" executed="<<executed<<" ok="<<ok<<std::endl;
        }
        ImGui::EndPopup();
    }
    SceneDiagnostics::Draw(scene,inspector);
    return reset;
}
void MenubarUI::MenuButtons()
{
    FileMenu();
    EditMenu();
    WindowMenu();
    ToolMenu();
}
void MenubarUI::FileMenu()
{
    if (ImGui::BeginMenu("File"))
    {
        if (ControlHelp::Menu("New","Create a blank scene", Shortcuts::Key(Shortcuts::NewScene)))
        {
            m_pCreateNewSceneCommand->Execute();

            ImGui::CloseCurrentPopup();
        }
        if (ControlHelp::Menu("Open...","Open a scene from disk", Shortcuts::Key(Shortcuts::OpenScene)))
        {
            m_pOpenSceneCommand->Execute();

            ImGui::CloseCurrentPopup();
        }
        if(ControlHelp::Menu("Example Scenes...","Browse editable copies of built-in scenes"))Examples::open=true;
        if(ControlHelp::Menu("Save As...","Save to a new scene file"))EditorSession::Get().Save(true);
        if (ControlHelp::Menu("Save","Write changes to disk", Shortcuts::Key(Shortcuts::SaveScene)))
        {
            m_pSaveSceneCommand->Execute();

            ImGui::CloseCurrentPopup();
        }
        if (ControlHelp::Menu("Exit","Close the editor"))
        {
            if(EditorSession::Get().Confirm(true))Locator::GetInputManagerService()->QuitGame();

            ImGui::CloseCurrentPopup();
        }

        ImGui::EndMenu();
    }
}
void MenubarUI::EditMenu()
{
    if (ImGui::BeginMenu("Edit"))
    {
        auto* inspector = Locator::GetEditorService()->GetUI<InspectorUI>();
        if(ImGui::MenuItem("Keyboard shortcuts..."))Shortcuts::open=true;
        if(ControlHelp::Menu("History","Inspect the scene edit history",Shortcuts::Key(Shortcuts::History)))inspector->History().show=true;
        if (ControlHelp::Menu("Undo","Undo a scene edit",Shortcuts::Key(Shortcuts::Undo),inspector->CanRestore(false),"No changes to undo.")) inspector->Restore(false);
        if (ControlHelp::Menu("Redo","Redo a scene edit",Shortcuts::Key(Shortcuts::Redo),inspector->CanRestore(true),"No changes to redo.")) inspector->Restore(true);
        ImGui::Separator();
        if (ControlHelp::Menu("Fullscreen","Toggle fullscreen display"))
        {
            Graphics* pGraphics{ Locator::GetGraphicsService() };
            if (!pGraphics->GetIsFullscreen())
                pGraphics->SetFullscreen(true);
            else
                pGraphics->SetFullscreen(false);

            ImGui::CloseCurrentPopup();
        }

        ImGui::EndMenu();
    }
}
void MenubarUI::WindowMenu()
{
    if (ImGui::BeginMenu("Window"))
    {
        auto* editor = Locator::GetEditorService();
        ImGui::MenuItem("Saved layouts...",nullptr,&EditorSession::Get().layoutWindow);
        ImGui::MenuItem("Prefabs",nullptr,&PrefabPanel::open);
        ImGui::MenuItem("Primitives",nullptr,&Blockout::open);
        ImGui::MenuItem("All scene colliders",nullptr,&ColliderPreview::all);
        if(ImGui::BeginMenu("Light visualization")){
            ImGui::MenuItem("Show gizmos",nullptr,&LightPreview::enabled);
            if(ImGui::MenuItem("All resolved lights",nullptr,LightPreview::slot<0)){
                LightPreview::slot=-1;LightPreview::enabled=true;
            }
            for(int i=0;i<LightingSettings::Capacity;++i){
                auto name="Local slot "+std::to_string(i+1);
                if(ImGui::MenuItem(name.c_str(),nullptr,LightPreview::slot==i)){
                    LightPreview::slot=i;LightPreview::enabled=true;
                }
            }
            if(ImGui::MenuItem("Directional sun",nullptr,LightPreview::slot==LightingSettings::Capacity)){
                LightPreview::slot=LightingSettings::Capacity;LightPreview::enabled=true;
            }
            ImGui::EndMenu();
        }
        ImGui::MenuItem("Scene health checker",nullptr,&SceneDiagnostics::open);
        ImGui::MenuItem("Viewport", nullptr, editor->GetUI<ViewportUI>()->CanRenderUI());
        ControlHelp::Describe("Show or hide the viewport panel");
        ImGui::MenuItem("Inspector", nullptr, editor->GetUI<InspectorUI>()->CanRenderUI());
        ControlHelp::Describe("Show or hide the inspector panel");
        ImGui::MenuItem("Console", nullptr, editor->GetUI<ConsoleUI>()->CanRenderUI());
        ControlHelp::Describe("Show or hide the console panel");
        ImGui::MenuItem("Hierarchy", nullptr, editor->GetUI<HierarchyUI>()->CanRenderUI());
        ControlHelp::Describe("Show or hide the hierarchy panel");
        ImGui::MenuItem("Camera preview", nullptr, editor->GetUI<CameraViewportUI>()->CanRenderUI());
        ControlHelp::Describe("Show or hide the camera preview panel");
        ImGui::MenuItem("Content browser", nullptr, editor->GetUI<ContentBrowserUI>()->CanRenderUI());
        ControlHelp::Describe("Show or hide the content browser panel");
        ImGui::EndMenu();
    }
}
void MenubarUI::ToolMenu()
{
    if (ImGui::BeginMenu("Tool"))
    {
        if (ControlHelp::Menu("Close scene","Close the active tab"))
        {
            EditorSession::Get().CloseCurrentTab();

            ImGui::CloseCurrentPopup();
        }

        ImGui::EndMenu();
    }
}
void MenubarUI::EndMenuBar()
{
	ImGuiWindow* window = ImGui::GetCurrentWindow();
	if (window->SkipItems)
		return;
	ImGuiContext& g = *GImGui;

	// Nav: When a move request within one of our child menu failed, capture the request to navigate among our siblings.
	if (ImGui::NavMoveRequestButNoResultYet() && (g.NavMoveDir == ImGuiDir_Left || g.NavMoveDir == ImGuiDir_Right) && (g.NavWindow->Flags & ImGuiWindowFlags_ChildMenu))
	{
		// Try to find out if the request is for one of our child menu
		ImGuiWindow* nav_earliest_child = g.NavWindow;
		while (nav_earliest_child->ParentWindow && (nav_earliest_child->ParentWindow->Flags & ImGuiWindowFlags_ChildMenu))
			nav_earliest_child = nav_earliest_child->ParentWindow;
		if (nav_earliest_child->ParentWindow == window && nav_earliest_child->DC.ParentLayoutType == ImGuiLayoutType_Horizontal && (g.NavMoveFlags & ImGuiNavMoveFlags_Forwarded) == 0)
		{
			// To do so we claim focus back, restore NavId and then process the movement request for yet another frame.
			// This involve a one-frame delay which isn't very problematic in this situation. We could remove it by scoring in advance for multiple window (probably not worth bothering)
			const ImGuiNavLayer layer = ImGuiNavLayer_Menu;
			IM_ASSERT(window->DC.NavLayersActiveMaskNext & (1 << layer)); // Sanity check
			ImGui::FocusWindow(window);
			ImGui::SetNavID(window->NavLastIds[layer], layer, 0, window->NavRectRel[layer]);
			g.NavDisableHighlight = true; // Hide highlight for the current frame so we don't see the intermediary selection.
			g.NavDisableMouseHover = g.NavMousePosDirty = true;
			ImGui::NavMoveRequestForward(g.NavMoveDir, g.NavMoveClipDir, g.NavMoveFlags, g.NavMoveScrollFlags); // Repeat
		}
	}

	IM_MSVC_WARNING_SUPPRESS(6011); // Static Analysis false positive "warning C6011: Dereferencing NULL pointer 'window'"
	// IM_ASSERT(window->Flags & ImGuiWindowFlags_MenuBar); // NOTE(Yan): Needs to be commented out because Jay
	IM_ASSERT(window->DC.MenuBarAppending);
	ImGui::PopClipRect();
	ImGui::PopID();
	window->DC.MenuBarOffset.x = window->DC.CursorPos.x - window->Pos.x; // Save horizontal position so next append can reuse it. This is kinda equivalent to a per-layer CursorPos.
	g.GroupStack.back().EmitItem = false;
	ImGui::EndGroup(); // Restore position on layer 0
	window->DC.LayoutType = ImGuiLayoutType_Vertical;
	window->DC.NavLayerCurrent = ImGuiNavLayer_Main;
	window->DC.MenuBarAppending = false;
}