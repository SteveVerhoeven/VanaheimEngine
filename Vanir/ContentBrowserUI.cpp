#include "VanirPCH.h"
#include "PanelTools.h"
#include "ContentBrowserUI.h"
#include <Texture.h>
#include "AssetShelf.h"
#include "PrefabAsset.h"
#include "ControlHelp.h"
#include "Glyph.h"
#include "Window.h"
#include "EditorSession.h"
#include "Scene.h"
#include "Material_Basic.h"

static const std::filesystem::path s_GameAssetPath{ "../Game/Assets" };

ContentBrowserUI::ContentBrowserUI()
	: UI("ContentBrowser")
	, m_UIChanged(true)
	, m_CurrentDirectory(s_GameAssetPath)
	, m_pDirectoryIcon(nullptr)
	, m_pFileIcon(nullptr)
	, m_pSceneIcon(nullptr)
	, m_pMeshIcon(nullptr)
{
	ResourceManager* pResourceManager = Locator::GetResourceManagerService();

	// PERFORMANCE: Load textures ONCE. Reusing these pointers in the draw loop 
	// prevents the GPU from stalling and the CPU from re-loading data from disk.
	m_pDirectoryIcon = pResourceManager->LoadTexture("Resources/Icon/DirectoryIcon.png", true);
	m_pFileIcon = pResourceManager->LoadTexture("Resources/Icon/FileIcon.png", true);
	m_pSceneIcon = pResourceManager->LoadTexture("Resources/Icon/VanaheimSceneIcon.png", true);
	m_pMeshIcon = pResourceManager->LoadTexture("Resources/Icon/MeshIcon.png", true);
}

void ContentBrowserUI::Initialize(const Vanir& /*vEditor*/)
{
	// Build the initial tree and fill the file cache
	m_treeDirty=m_UIChanged=true;
}

void ContentBrowserUI::Update()
{
    auto& session=EditorSession::Get();
    if(!indexed && session.Ready()){
        catalog.Start(AssetLinks::IndexFile(),session.CanWrite());
        indexed=true;m_UIChanged=m_treeDirty=true;
    }
    if(indexed && catalog.Changed()){m_UIChanged=m_treeDirty=true;m_previews.Clear();}
    auto files=Locator::GetWindowService()->TakeDrops();
    if(files.empty())return;
    namespace fs=std::filesystem;
    size_t copied=0;
    for(const auto& input:files){
        try{
            fs::path source(input);
            if(!fs::is_regular_file(source) || source.filename().native().find(L':')!=std::wstring::npos)continue;
            const auto ext=source.extension().wstring();
            if(ext!=L".glb" && ext!=L".obj" && ext!=L".gltf" && ext!=L".bin" && ext!=L".png" &&
               ext!=L".bmp" && ext!=L".jpg" && ext!=L".tga" && ext!=L".dds")continue;
            const auto destination=m_CurrentDirectory/source.filename();
            if(fs::copy_file(source,destination,fs::copy_options::skip_existing))++copied;
        }catch(const fs::filesystem_error&){continue;}
    }
    m_UIChanged=true;
    editorLayout.assets=0;collection.clear();m_search.Clear();m_type=0;
    ActivateUI();
    const auto message=std::to_wstring(copied)+L" of "+std::to_wstring(files.size())+
        L" assets copied into "+m_CurrentDirectory.wstring()+L". Existing names and unsupported files are skipped.";
    MessageBoxW(nullptr,message.c_str(),L"Import assets",MB_OK);

}

void ContentBrowserUI::FixedUpdate()
{
	// PERFORMANCE: Only hit the disk and rebuild the tree when a change is flagged.
	// This removes the heavy I/O overhead from your main loop.
	if (m_UIChanged || cachedTab!=editorLayout.assets)
	{
        if(m_treeDirty){
            if(indexed)catalog.Discover();
            try{m_RootNode=CreateDirectryNodeTreeFromPath(s_GameAssetPath);}
            catch(const std::filesystem::filesystem_error&){m_CurrentDirectory=s_GameAssetPath;}
            m_treeDirty=false;
        }
        RefreshCache();
        cachedTab=editorLayout.assets;
		m_UIChanged = false;
	}

	m_RootNode.UpdateDirectoryNodesMarkedDelete();
}

void ContentBrowserUI::Navigate(const std::filesystem::path& path)
{
    if(path!=m_CurrentDirectory){
        if(backward.size()>=64)backward.erase(backward.begin());
        backward.push_back(m_CurrentDirectory);forward.clear();m_CurrentDirectory=path;
    }
    editorLayout.assets=0;m_search.Clear();m_type=0;collection.clear();m_UIChanged=true;
}
void ContentBrowserUI::InspectAsset(const std::filesystem::path& path)
{
    details=path;references=AssetCatalog::References(path);
    if(Shelf::References(path))references.push_back("Live import or pending dependency scan");
    strncpy_s(tag,sizeof(tag),catalog.Collection(path).c_str(),_TRUNCATE);
    auto* scene=Locator::GetSceneManagerService()->GetActiveGameScene();
    if(!scene)return;
    const auto key=AssetLinks::Key(path);
    for(auto* obj:scene->GetObjects()){
        auto* model=obj->GetComponent<ModelComponent>();
        if(model && !model->GetFilePath().empty() && AssetLinks::Key(AssetLinks::Resolve(model->GetFilePath()))==key)
            references.push_back("Scene / "+obj->GetComponent<NameComponent>()->GetName()+" / mesh");
        auto* mat=model?dynamic_cast<Material_Basic*>(model->GetMaterial()):nullptr;
        if(!mat)continue;
        const auto& s=mat->GetSurface();
        for(auto* slot:{&s.baseColor,&s.metallicRoughness,&s.normal})
            if(!slot->empty() && AssetLinks::Key(AssetLinks::Resolve(*slot))==key){
                references.push_back("Scene / "+obj->GetComponent<NameComponent>()->GetName());
                break;
            }
    }
}
// Run only in the disposable Actions package. Drive the real cache and tabs.
void ContentBrowserUI::SmokeBrowser(int frame) try {
    if(frame<140 || frame>149 || !GetEnvironmentVariableA("GITHUB_ACTIONS",nullptr,0))return;
    const auto wedge=s_GameAssetPath/"Workshop/Wedge.obj";
    static unsigned long long id=0;
    if(frame==140){
        m_RenderUI=true;
        editorLayout.assets=1;
        editorLayout.assetTools=true;
        collection.clear();
        m_type=1;
        strcpy_s(m_search.InputBuf,"workshop/");
        m_search.Build();
        RefreshCache();
        if(m_DirectoryCache.size()<4)throw std::runtime_error("Folder search");
        id=catalog.Track(wedge);
        catalog.Tag(wedge,true,"Test props");
    }
    if(frame==141){
        m_type=5;
        RefreshCache();
        if(m_DirectoryCache.empty())throw std::runtime_error("Prefab results");
        for(auto& f:m_DirectoryCache)if(f.Path.extension()!=".prefab")throw std::runtime_error("Prefab filter");
    }
    if(frame==142){
        m_type=1;editorLayout.assets=2;
        strcpy_s(m_search.InputBuf,"Test props");
        m_search.Build();
        RefreshCache();
        if(m_DirectoryCache.size()!=1 || m_DirectoryCache[0].Path!=wedge || !id ||
           m_DirectoryCache[0].id!=id || Preview::Build(wedge).size()!=8)
            throw std::runtime_error("Favorite, collection search, ID or OBJ preview");
        std::ofstream("smoke-qol08.txt")<<"Folder, prefab, favorite, collection, ID and thumbnail passed\n";
    }
    if(frame==149){
        catalog.Tag(wedge,false,"");
        editorLayout.assets=1;m_type=0;m_search.Clear();m_UIChanged=true;
        m_RenderUI=false;
    }
}catch(const std::exception& e){std::ofstream("smoke-errors.txt",std::ios::app)<<"Browser "<<frame<<" "<<e.what()<<std::endl;}

void ContentBrowserUI::ShowWindow()
{
	if (!m_RenderUI)
		return;

	ImGuiWindowFlags window_flags = ImGuiWindowFlags_None;
	if(ControlHelp::Smoke() && ImGui::GetFrameCount()>=140 && ImGui::GetFrameCount()<=148){
        auto pos=ImGui::GetMainViewport()->Pos;
        ImGui::SetNextWindowDockID(0);
        ImGui::SetNextWindowPos({pos.x+ImGui::GetMainViewport()->Size.x-478,pos.y+72});
        ImGui::SetNextWindowSize({470,330});
        if(ImGui::GetFrameCount()==140)ImGui::SetNextWindowFocus();
    }
    BeginWindowBase(window_flags);
    const float em=ImGui::GetFontSize();
    const char* tabs[]={"Folder","Project","Favorites"};
    for(int i=0;i<3;++i){
        if(i)PanelTools::ContinueRow(5.f);
        const bool active=editorLayout.assets==i;
        ImGui::PushStyleColor(ImGuiCol_Button,ImGui::GetStyleColorVec4(active?ImGuiCol_TabActive:ImGuiCol_Tab));
        if(ImGui::Button(tabs[i]) && !active){
            editorLayout.assets=i;
            collection.clear();
            m_UIChanged=true;
        }
        ImGui::PopStyleColor();
        if(active){
            auto a=ImGui::GetItemRectMin(),b=ImGui::GetItemRectMax();
            ImGui::GetWindowDrawList()->AddLine({a.x,b.y-1},{b.x,b.y-1},ImGui::GetColorU32(ImGuiCol_CheckMark),2);
        }
        ControlHelp::Describe(i==0?"Browse the current folder":i==1?"Search all project assets":"Browse starred assets");
    }
    PanelTools::ContinueRow(7.f);
    ImGui::SetNextItemWidth((std::max)(7.f*em,(std::min)(12.f*em,ImGui::GetContentRegionAvail().x-24.5f*em)));
    if(ImGui::InputTextWithHint("##assets","Path or collection",m_search.InputBuf,sizeof(m_search.InputBuf))){
        m_search.Build();m_UIChanged=true;
    }
    PanelTools::ContinueRow(2.f);
    if(PanelTools::Fold("Asset navigation and filters",editorLayout.assetTools)){
        auto travel=[&](const char* title,auto& from,auto& to){
            PanelTools::ContinueRow(1.5f);
            ImGui::BeginDisabled(from.empty());
            if(ControlHelp::Small(title,*title=='<'?"Back one folder":"Forward one folder",nullptr,"No folder history.") && !from.empty()){
                to.push_back(m_CurrentDirectory);m_CurrentDirectory=from.back();from.pop_back();
                Navigate(m_CurrentDirectory);
            }
            ImGui::EndDisabled();
        };
        travel("<",backward,forward);travel(">",forward,backward);
        if(m_CurrentDirectory!=s_GameAssetPath){PanelTools::ContinueRow(2.f);DrawBackButton();}
        PanelTools::ContinueRow(4.f);
        if(ControlHelp::Small("Refresh","Reload folders and thumbnails")){m_previews.Clear();m_UIChanged=m_treeDirty=true;}
        PanelTools::ContinueRow(3.f);
        if(ControlHelp::Small("Path","Go to an asset folder"))ImGui::OpenPopup("Navigate");
        if(ImGui::BeginPopup("Navigate")){
            for(auto folder=m_CurrentDirectory;!folder.empty();folder=folder.parent_path()){
                if(ImGui::Selectable(folder.generic_string().c_str()))Navigate(folder);
                if(folder==s_GameAssetPath || folder==folder.parent_path())break;
            }
            ImGui::EndPopup();
        }
        PanelTools::ContinueRow(7.f);
        ImGui::SetNextItemWidth(7.f*em);
        if(ImGui::Combo("##type",&m_type,"All assets\0Models\0Textures\0Scenes\0Folders\0Prefabs\0"))m_UIChanged=true;
    }
    PanelTools::ContinueRow(3.4f);
    if(ImGui::SmallButton((m_type || bySize || !collection.empty())?"Filter *":"Filter"))ImGui::OpenPopup("Asset filters");
    if(ImGui::BeginPopup("Asset filters")){
        if(ImGui::Selectable("Find missing assets...")){
            missingAssets=catalog.Missing();showMissing=true;
        }
        if(ImGui::Checkbox("Largest first",&bySize))m_UIChanged=true;
        if(!collection.empty())ImGui::Text("Collection  %s",collection.c_str());
        if(ImGui::Button("Reset filters")){collection.clear();m_type=0;bySize=false;m_search.Clear();m_UIChanged=true;}
        ImGui::EndPopup();
    }
    if(showMissing){ImGui::OpenPopup("Missing assets");showMissing=false;}
    if(ImGui::BeginPopupModal("Missing assets",nullptr,ImGuiWindowFlags_AlwaysAutoResize)){
        ImGui::TextWrapped("Restore copies a matching file to the missing path. Existing files are never replaced.");
        ImGui::BeginChild("Missing list",{480,200});
        if(missingAssets.empty())ImGui::TextDisabled("All indexed assets are present.");
        for(auto& path:missingAssets){
            ImGui::PushID(path.c_str());
            if(path.empty())ImGui::TextDisabled("Restored");
            else{
                ImGui::BeginDisabled(!EditorSession::Get().CanWrite());
                if(ImGui::SmallButton("Restore...")){
                    const auto src=WindowsUtils::FileDialogs::OpenFile("Project assets\0*.*\0");
                    if(!src.empty()){
                        if(catalog.RestoreMissing(path,src)){
                            m_treeDirty=m_UIChanged=true;
                            m_previews.Clear();path.clear();
                        }else MessageBoxA(nullptr,"Check file type, destination folder and permissions.","Restore failed",MB_OK);
                    }
                }
                ImGui::EndDisabled();
                ImGui::SameLine();ImGui::TextUnformatted(path.c_str());
            }
            ImGui::PopID();
        }
        ImGui::EndChild();
        if(ImGui::Button("Close"))ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
    if(!catalog.warning.empty())ImGui::TextWrapped("%s",catalog.warning.c_str());
    const bool demo=GetEnvironmentVariableA("VANAHEIM_SMOKE",nullptr,0)!=0;
    if(demo && ImGui::GetFrameCount()==7)InspectAsset(s_GameAssetPath/"Textures/BenchmarkSteelBase.bmp");
    if(!details.empty())ImGui::OpenPopup("Asset details");
    if(ImGui::BeginPopupModal("Asset details",nullptr,ImGuiWindowFlags_AlwaysAutoResize)){
        ImGui::TextUnformatted(details.filename().string().c_str());
        ImGui::TextDisabled("Project ID   %llu",catalog.Track(details));
        ImGui::InputText("Collection",tag,sizeof(tag));
        if(ImGui::Button("Apply")){catalog.Tag(details,catalog.Star(details),tag);m_UIChanged=true;}
        ImGui::SameLine();
        if(ImGui::Button("Show collection")){
            catalog.Tag(details,catalog.Star(details),tag);
            collection=tag;editorLayout.assets=1;m_UIChanged=true;m_type=0;m_search.Clear();
            details.clear();ImGui::CloseCurrentPopup();
        }
        ImGui::Separator();ImGui::TextDisabled("REFERENCES   /   SAVED FILES AND OPEN SCENE");
        if(references.empty())ImGui::TextDisabled("No matches in scanned files");
        ImGui::BeginChild("Refs",{380,125});
        for(const auto& item:references)ImGui::TextUnformatted(item.c_str());
        ImGui::EndChild();
        if(ImGui::Button("Close") || (demo && ImGui::GetFrameCount()==9)){details.clear();ImGui::CloseCurrentPopup();}
        ImGui::EndPopup();
    }
    if(!m_moving.empty())ImGui::OpenPopup("Move or rename");
    if(ImGui::BeginPopupModal("Move or rename",nullptr,ImGuiWindowFlags_AlwaysAutoResize)){
        ImGui::TextUnformatted("Path relative to Assets, including extension");
        ImGui::SetNextItemWidth(400);
        ImGui::InputText("##destination",m_target,sizeof(m_target));
        ImGui::TextDisabled("Use an existing folder. External model dependencies may need edits.");
        if(!m_moveError.empty())ImGui::TextWrapped("%s",m_moveError.c_str());
        if(ImGui::Button("Cancel")){m_moving.clear();ImGui::CloseCurrentPopup();}
        ImGui::SameLine();
        if(ImGui::Button("Apply")){
            bool moved=false;
            try{
                std::filesystem::path target(m_target);
                if(!target.empty() && !target.has_root_path() && !strchr(m_target,':'))
                    {
                    auto dest=(s_GameAssetPath/target).lexically_normal();
                    moved=Shelf::MoveAsset(catalog,m_moving,dest);
                }
            }catch(const std::exception&){}
            if(moved){m_moving.clear();m_previews.Clear();m_UIChanged=m_treeDirty=true;ImGui::CloseCurrentPopup();}
            else m_moveError="Check the destination, file extension and permissions. Wait for imports to finish.";
        }
        ImGui::EndPopup();
    }
    if(!m_delete.empty())ImGui::OpenPopup("Delete asset?");
    if(ImGui::BeginPopupModal("Delete asset?",nullptr,ImGuiWindowFlags_AlwaysAutoResize)){
        ImGui::TextWrapped("Move %s to Recovery/Trash? External references may break.",m_delete.string().c_str());
        if(ImGui::Button("Cancel")){m_delete.clear();ImGui::CloseCurrentPopup();}
        ImGui::SameLine();
        if(ImGui::Button("Move to trash")){
            InspectAsset(m_delete);details.clear();
            if(!references.empty())MessageBoxA(nullptr,"Possible references found. Check Asset details before removing this file.","Asset retained",MB_OK);
            else{
                std::error_code ec;
                std::filesystem::create_directories("Recovery/Trash",ec);
                auto dest=std::filesystem::path("Recovery/Trash")/(std::to_wstring(GetTickCount64())+L"-"+m_delete.filename().wstring());
                if(ec || !MoveFileExW(m_delete.c_str(),dest.c_str(),MOVEFILE_WRITE_THROUGH))
                    MessageBoxA(nullptr,"Could not archive asset.","Assets",MB_OK);
            }
            m_delete.clear();m_UIChanged=m_treeDirty=true;ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
    if(m_DirectoryCache.empty() && (m_type || m_search.IsActive() || !collection.empty())){
        ImGui::TextDisabled("No matching assets");
        ImGui::SameLine();
        if(ImGui::SmallButton("Clear search and filters")){
            m_type=0;m_search.Clear();collection.clear();m_UIChanged=true;
        }
    }else Draw();
    EndWindowBase();
}

void ContentBrowserUI::Draw()
{
	ImGuiWindow* pWindow = ImGui::FindWindowByName(m_Name.c_str());
	if (!pWindow) return;

	const ImVec2 windowSize = pWindow->Size;

	ImGuiTableFlags flags = ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_BordersInnerV;
	if(windowSize.y<185.f || windowSize.x<390.f)
    {
        DrawFoldersAndFiles(0);
    }
    else if (ImGui::BeginTable("Main", 2, flags))
	{
		ImGui::TableSetupColumn("Folder tree", ImGuiTableColumnFlags_NoClip, windowSize.x * 0.2f);
		ImGui::TableSetupColumn("Folder and files", ImGuiTableColumnFlags_NoClip, windowSize.x * 0.8f);
		ImGui::TableHeadersRow();

		float rowHeight = windowSize.y - (ImGui::TableGetHeaderRowHeight() * 3);

		ImGui::TableNextRow(ImGuiTableRowFlags_None, rowHeight);
		ImGui::TableNextColumn();

		// Draw the Folder hierarchy on the left
		DrawFolderHierarchy();

		// Next column
		ImGui::TableNextColumn();

		// Draw the Folder and Files on the right
		DrawFoldersAndFiles(rowHeight);

		ImGui::EndTable();
	}

	// Right click on empty space
	if (ImGui::BeginPopupContextWindow(0, 1, false))
	{
		if (ImGui::MenuItem("Create folder"))
		{
			std::filesystem::path currentPath = m_CurrentDirectory / "New Folder";
			std::error_code ec;
            if (std::filesystem::create_directory(currentPath,ec))
			{
				m_UIChanged = m_treeDirty = true;
			}
			ImGui::CloseCurrentPopup();
		}
		ImGui::EndPopup();
	}
}

void ContentBrowserUI::DrawBackButton()
{
	if (m_CurrentDirectory != s_GameAssetPath)
	{
		if (ImGui::SmallButton("Up"))
		{
			Navigate(m_CurrentDirectory.parent_path());
			m_UIChanged = true;
		}
	}
}

void ContentBrowserUI::RefreshCache()
{
	m_DirectoryCache.clear();
	std::error_code ec;
    if(!std::filesystem::is_directory(m_CurrentDirectory,ec))m_CurrentDirectory=s_GameAssetPath;

	// PERFORMANCE: Convert directory entries to a flat list once.
	// This avoids calling path() and filename() every single frame in Draw().
	auto add=[&](const std::filesystem::directory_entry& entry){
        if(m_search.IsActive()){
            auto searchable=entry.path().lexically_relative(s_GameAssetPath).generic_string();
            searchable+=" "+catalog.Collection(entry.path());
            if(!m_search.PassFilter(searchable.c_str()))return;
        }
		CachedFile file;
		file.Path = entry.path();
        if(entry.is_symlink())return;
        if(editorLayout.assets==2 && !catalog.Star(file.Path))return;
        if(!collection.empty() && collection!=catalog.Collection(file.Path))return;
        if(entry.is_regular_file()){file.bytes=entry.file_size();if(indexed)file.id=catalog.Track(file.Path);}
        file.displayPath=file.Path.generic_string();
		file.FileName = file.Path.filename().string();
		file.IsDirectory = entry.is_directory();
		file.Icon = ChooseWhichIcon(entry);
        auto ext=file.Path.extension();
        const bool imageFile=ext==".bmp" || ext==".png" || ext==".jpg" || ext==".dds" || ext==".tga";
        if((m_type==1 && file.Icon!=m_pMeshIcon)||(m_type==2 && !imageFile)||
           (m_type==3 && file.Icon!=m_pSceneIcon)||(m_type==4 && !file.IsDirectory) ||
           (m_type==5 && (file.IsDirectory || ext!=".prefab")))return;
        if (!file.IsDirectory && imageFile &&
            file.bytes<=4*1024*1024 && m_DirectoryCache.size()<48)
        {
            file.thumbnail=Texture::Acquire(file.displayPath,Texture::ColorSpace::AssetDefault);
            if(file.thumbnail)file.Icon=file.thumbnail.get();
        }

		m_DirectoryCache.push_back(std::move(file));
    };
    try{
        if(editorLayout.assets!=0){
            for(const auto& item:std::filesystem::recursive_directory_iterator(s_GameAssetPath,std::filesystem::directory_options::skip_permission_denied))add(item);
        }else for(const auto& item:std::filesystem::directory_iterator(m_CurrentDirectory))add(item);
    }catch(const std::filesystem::filesystem_error&){m_CurrentDirectory=s_GameAssetPath;}
    std::sort(m_DirectoryCache.begin(),m_DirectoryCache.end(),[this](const CachedFile& a,const CachedFile& b){
        if(bySize && !a.IsDirectory && !b.IsDirectory && a.bytes!=b.bytes)return a.bytes>b.bytes;
        return a.IsDirectory!=b.IsDirectory?a.IsDirectory:a.Path<b.Path;
    });
}

Texture* ContentBrowserUI::ChooseWhichIcon(const std::filesystem::directory_entry& entry)
{
	if (entry.is_directory()) return m_pDirectoryIcon;

	auto ext = entry.path().extension();
	if (ext == ".Vanaheim") return m_pSceneIcon;
	if (ext == ".gltf" || ext == ".glb" || ext == ".prefab" || ext == ".obj") return m_pMeshIcon;

	// Default file icon
	return m_pFileIcon;
}

void ContentBrowserUI::DrawFoldersAndFiles(const float rowHeight)
{
	static float padding = 16.f;
	static float thumbnailSize = 48.f;

	const float dpi=ImGui::GetFontSize()/15.f;
    const bool compact=ImGui::GetWindowHeight()<185.f*dpi;
    float iconSize=(compact?24.f:thumbnailSize)*dpi;
    float cellSize = compact?106.f*dpi:iconSize + padding;
	float panelWidth = ImGui::GetContentRegionAvail().x;
	int columnCount = (int)(panelWidth / (cellSize+6.f));
	columnCount=std::clamp(columnCount,1,48);

	if (ImGui::BeginTable("FoldersAndFiles", columnCount, ImGuiTableFlags_NoBordersInBody))
	{
		for (const auto& file : m_DirectoryCache)
		{
			ImGui::TableNextColumn();
			ImGui::PushID(file.displayPath.c_str());

			ImGui::PushStyleColor(ImGuiCol_Button, ImVec4{ 0,0,0,0 });
			if(file.Icon==m_pDirectoryIcon || file.Icon==m_pSceneIcon || file.Icon==m_pFileIcon || file.Icon==m_pMeshIcon){
                ImGui::InvisibleButton("asset",{iconSize+10,iconSize+6});
                auto a=ImGui::GetItemRectMin();
                if(ImGui::IsItemHovered()) ImGui::GetWindowDrawList()->AddRectFilled(a,ImGui::GetItemRectMax(),IM_COL32(50,76,108,255),4);
                if(ImGui::IsItemVisible() && (file.Icon!=m_pMeshIcon || !m_previews.Draw(file.Path,{a.x+5,a.y+3},iconSize)))
                    Glyph::Draw(ImGui::GetWindowDrawList(),{a.x+5,a.y+3},iconSize,file.IsDirectory?Glyph::Folder:
                    file.Icon==m_pMeshIcon?Glyph::Cube:file.Icon==m_pSceneIcon?Glyph::SceneFile:Glyph::Document);
            }else ImGui::ImageButton((ImTextureID)file.Icon->GetShaderResourceView(),{iconSize,iconSize});
			ImGui::PopStyleColor();
            if(ControlHelp::Smoke() && ImGui::GetFrameCount()>=142 && file.Path.filename()=="Wedge.obj"){
                auto a=ImGui::GetItemRectMin();
                Shelf::smokeSource={a.x+12,a.y+12};
            }
            if(!file.IsDirectory && catalog.Star(file.Path)){
                auto a=ImGui::GetItemRectMin();
                ImGui::GetWindowDrawList()->AddCircleFilled({a.x+6,a.y+6},4,IM_COL32(255,195,77,255));
            }
            if(ImGui::IsItemHovered()){
                ImGui::BeginTooltip();
                ImGui::TextUnformatted(file.displayPath.c_str());
                if(file.id)ImGui::TextDisabled("ID %llu    %llu bytes",file.id,file.bytes);
                const float side=154.f*dpi;
                if(file.Icon==m_pMeshIcon){
                    auto here=ImGui::GetCursorScreenPos();
                    ImGui::Dummy({side,side});
                    m_previews.Draw(file.Path,here,side);
                }else if(!file.IsDirectory && file.Icon && file.Icon!=m_pFileIcon && file.Icon!=m_pSceneIcon)
                    ImGui::Image(file.Icon->GetShaderResourceView(),{side,side});
                ImGui::EndTooltip();
            }
            const bool navigate=ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left);

			// Drag & Drop
			if (ImGui::BeginDragDropSource())
			{
				std::filesystem::path relPath = std::filesystem::relative(file.Path, s_GameAssetPath);
				const wchar_t* itemPath = relPath.c_str();
				ImGui::SetDragDropPayload("CONTENT_BROWSER_ITEM", itemPath, (wcslen(itemPath) + 1) * sizeof(wchar_t));
				ImGui::TextUnformatted(file.FileName.c_str());
                ImGui::EndDragDropSource();
			}

			// Context Menu
			if (ImGui::BeginPopupContextItem())
			{
				auto extension=file.Path.extension();
                if(!file.IsDirectory && (extension==".png" || extension==".bmp" || extension==".jpg") &&
                   ImGui::MenuItem("Bake BC3 DDS"))
                {
                    if(FAILED(Texture::BakeDDS(file.Path.wstring(),file.Path.wstring()+L".dds")))
                        MessageBoxA(nullptr,"DDS already exists or dimensions must be multiples of four up to 4096.","Texture bake",MB_OK);
                    else m_UIChanged=true;
                }
                if(!file.IsDirectory && file.Icon!=m_pSceneIcon && EditorSession::Get().CanWrite() && ImGui::MenuItem("Move or rename...")){
                    m_moving=file.Path;m_moveError.clear();
                    auto path=file.Path.lexically_relative(s_GameAssetPath).generic_string();
                    strncpy_s(m_target,sizeof(m_target),path.c_str(),_TRUNCATE);
                }
                if(ImGui::MenuItem("Copy asset path")) ImGui::SetClipboardText(file.Path.string().c_str());
                if(file.Icon==m_pMeshIcon && ImGui::MenuItem("Place in scene"))Shelf::Drop(file.Path);
                if(file.Icon==m_pMeshIcon && !file.IsDirectory &&
                   (extension!=".prefab" || !PrefabAsset::IsHierarchy(file.Path)) &&
                   ImGui::MenuItem("Paint in viewport..."))Shelf::PickBrush(file.Path);
                if(!file.IsDirectory){
                    bool star=catalog.Star(file.Path);
                    if(ImGui::MenuItem(star?"Remove favorite":"Add favorite")){
                        catalog.Tag(file.Path,!star,catalog.Collection(file.Path));m_UIChanged=true;
                    }
                    if(ImGui::MenuItem("Details and references..."))InspectAsset(file.Path);
                    if(file.Icon!=m_pSceneIcon && EditorSession::Get().CanWrite() && ImGui::MenuItem("Move to trash..."))m_delete=file.Path;
                }
				ImGui::EndPopup();
			}

			// Navigation
			if (navigate)
			{
				if (file.IsDirectory)
				{
					Navigate(file.Path);
					m_UIChanged = true;
                }else if(file.Icon==m_pMeshIcon)Shelf::Drop(file.Path);
            }

            if(compact)ImGui::SameLine();
            ImGui::TextWrapped("%s", file.FileName.c_str());
			ImGui::PopID();
		}
		ImGui::EndTable();
	}

	if(!compact) DrawSliders(padding, thumbnailSize, rowHeight);
}

void ContentBrowserUI::DrawFolderHierarchy()
{
	ImGui::PushID(&m_RootNode);
	if (m_RootNode.HasFlag(State_Flags::IS_DIRECTORY))
	{
		ImGui::SetNextItemOpen(true, ImGuiCond_Once);
		RecursivelyDisplayDirectoryNode(m_RootNode);
	}
	ImGui::PopID();
}

void ContentBrowserUI::RecursivelyDisplayDirectoryNode(DirectoryNode& parentNode)
{
	ImGui::PushID(&parentNode);

	ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_SpanAvailWidth | ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_OpenOnDoubleClick;
	if (!parentNode.hasDirectoriesInChildren())
		flags |= ImGuiTreeNodeFlags_Leaf;

	if (parentNode.HasFlag(State_Flags::IS_OPEN))
		ImGui::SetNextItemOpen(true, ImGuiCond_Always);

	bool opened = ImGui::TreeNodeEx("##folder", flags, "%s",parentNode.FileName.c_str());

	if (ImGui::IsItemClicked())
	{
		Navigate(parentNode.FullPath);
		m_UIChanged = true;

		if (opened) parentNode.AddFlags(State_Flags::IS_OPEN);
		else parentNode.RemoveFlag(State_Flags::IS_OPEN);
	}

	if (opened)
	{
		for (auto& child : parentNode.Children)
			RecursivelyDisplayDirectoryNode(child);
		ImGui::TreePop();
	}
	ImGui::PopID();
}

void ContentBrowserUI::DrawSliders(float& padding, float& thumbnailSize, const float rowHeight)
{
	(void)rowHeight;
    if (!ImGui::CollapsingHeader("Icon size")) return;
	ImGui::SliderFloat("Thumbnail Size", &thumbnailSize, 48, 70);
	ImGui::SliderFloat("Padding", &padding, 16, 32);
}

DirectoryNode ContentBrowserUI::CreateDirectryNodeTreeFromPath(const std::filesystem::path& rootPath)
{
	DirectoryNode rootNode{};
	rootNode.FullPath = rootPath.string();
	rootNode.FileName = rootPath.filename().string();
	if (std::filesystem::is_directory(rootPath))
	{
		rootNode.AddFlags(State_Flags::IS_DIRECTORY);
		RecursivelyAddDirectoryNodes(rootNode, std::filesystem::directory_iterator(rootPath));
	}
	return rootNode;
}

void ContentBrowserUI::RecursivelyAddDirectoryNodes(DirectoryNode& parentNode, std::filesystem::directory_iterator directoryIterator)
{
	for (const auto& entry : directoryIterator)
	{
		if (!entry.is_directory() || entry.is_symlink()) continue;

		DirectoryNode& childNode = parentNode.Children.emplace_back();
		childNode.FullPath = entry.path().string();
		childNode.FileName = entry.path().filename().string();
		childNode.AddFlags(State_Flags::IS_DIRECTORY);

		RecursivelyAddDirectoryNodes(childNode, std::filesystem::directory_iterator(entry.path()));
	}

	std::sort(parentNode.Children.begin(), parentNode.Children.end(), [](const DirectoryNode& a, const DirectoryNode& b) {
		return a.FileName < b.FileName;
		});
}