#include "VanirPCH.h"
#include "ContentBrowserUI.h"
#include <Texture.h>
#include "AssetShelf.h"
#include "Glyph.h"
#include "Window.h"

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
    m_project=false;m_search.Clear();m_type=0;
    ActivateUI();
    const auto message=std::to_wstring(copied)+L" of "+std::to_wstring(files.size())+
        L" assets copied into "+m_CurrentDirectory.wstring()+L". Existing names and unsupported files are skipped.";
    MessageBoxW(nullptr,message.c_str(),L"Import assets",MB_OK);

}

void ContentBrowserUI::FixedUpdate()
{
	// PERFORMANCE: Only hit the disk and rebuild the tree when a change is flagged.
	// This removes the heavy I/O overhead from your main loop.
	if (m_UIChanged)
	{
        if(m_treeDirty){
            try{m_RootNode=CreateDirectryNodeTreeFromPath(s_GameAssetPath);}
            catch(const std::filesystem::filesystem_error&){m_CurrentDirectory=s_GameAssetPath;}
            m_treeDirty=false;
        }
        RefreshCache();
		m_UIChanged = false;
	}

	m_RootNode.UpdateDirectoryNodesMarkedDelete();
}

void ContentBrowserUI::ShowWindow()
{
	if (!m_RenderUI)
		return;

	ImGuiWindowFlags window_flags = ImGuiWindowFlags_None;
	BeginWindowBase(window_flags);
	if (ImGui::SmallButton("Refresh")) {m_previews.Clear();m_UIChanged=m_treeDirty=true;}
    if(m_CurrentDirectory!=s_GameAssetPath) { ImGui::SameLine(); DrawBackButton(); }
    ImGui::SameLine();
    if(ImGui::SmallButton("Assets")){m_CurrentDirectory=s_GameAssetPath;m_UIChanged=true;m_project=false;}
    ImGui::SameLine();
    ImGui::SetNextItemWidth(135.f);
    if(ImGui::InputTextWithHint("##assets","Search assets",m_search.InputBuf,sizeof(m_search.InputBuf))){m_search.Build();m_UIChanged=true;}
    if(ImGui::IsItemHovered())ImGui::SetTooltip("Search assets by name");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(104);
    if(ImGui::Combo("##type",&m_type,"All assets\0Models\0Textures\0Scenes\0Folders\0"))m_UIChanged=true;
    ImGui::SameLine();
    if(ImGui::Checkbox("Project",&m_project))m_UIChanged=true;
    if(ImGui::IsItemHovered())ImGui::SetTooltip("Search across all asset folders");
    if(ImGui::GetWindowWidth()>550.f*ImGui::GetFontSize()/15.f){
        ImGui::SameLine();
        if(ImGui::SmallButton("Path")) ImGui::OpenPopup("Navigate");
        if(ImGui::BeginPopup("Navigate")){
            for(auto folder=m_CurrentDirectory;!folder.empty();folder=folder.parent_path()){
                if(ImGui::Selectable(folder.generic_string().c_str())){
                    m_CurrentDirectory=folder;m_UIChanged=true;m_search.Clear();m_type=0;m_project=false;
                }
                if(folder==s_GameAssetPath || folder==folder.parent_path())break;
            }
            ImGui::EndPopup();
        }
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
                    moved=Shelf::MoveAsset(m_moving,(s_GameAssetPath/target).lexically_normal());
            }catch(const std::exception&){}
            if(moved){m_moving.clear();m_previews.Clear();m_UIChanged=m_treeDirty=true;ImGui::CloseCurrentPopup();}
            else m_moveError="Check the destination, file extension and permissions. Wait for imports to finish.";
        }
        ImGui::EndPopup();
    }
    if(!m_delete.empty())ImGui::OpenPopup("Delete asset?");
    if(ImGui::BeginPopupModal("Delete asset?",nullptr,ImGuiWindowFlags_AlwaysAutoResize)){
        ImGui::TextWrapped("Permanently remove %s? Scene references may break.",m_delete.string().c_str());
        if(ImGui::Button("Cancel")){m_delete.clear();ImGui::CloseCurrentPopup();}
        ImGui::SameLine();
        if(ImGui::Button("Delete")){
            std::error_code ec;
            std::filesystem::remove(m_delete,ec);
            if(ec)MessageBoxA(nullptr,"Could not remove asset. Folders must be empty.","Assets",MB_OK);
            m_delete.clear();m_UIChanged=m_treeDirty=true;ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
    Draw();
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
		if (ImGui::Button("<-"))
		{
			m_CurrentDirectory = m_CurrentDirectory.parent_path();
			m_UIChanged = true;
		}
	}
}

void ContentBrowserUI::RefreshCache()
{
	m_DirectoryCache.clear();
	if (!std::filesystem::exists(m_CurrentDirectory)) return;

	// PERFORMANCE: Convert directory entries to a flat list once.
	// This avoids calling path() and filename() every single frame in Draw().
	auto add=[&](const std::filesystem::directory_entry& entry){
        if(!m_search.PassFilter(entry.path().filename().string().c_str()))return;
		CachedFile file;
		file.Path = entry.path();
        file.displayPath=file.Path.generic_string();
		file.FileName = file.Path.filename().string();
		file.IsDirectory = entry.is_directory();
		file.Icon = ChooseWhichIcon(entry);
        auto ext=file.Path.extension();
        const bool imageFile=ext==".bmp" || ext==".png" || ext==".jpg" || ext==".dds" || ext==".tga";
        if((m_type==1 && file.Icon!=m_pMeshIcon)||(m_type==2 && !imageFile)||
           (m_type==3 && file.Icon!=m_pSceneIcon)||(m_type==4 && !file.IsDirectory))return;
        if (!file.IsDirectory && imageFile &&
            entry.file_size()<=4*1024*1024 && m_DirectoryCache.size()<48)
        {
            file.thumbnail=Texture::Acquire(file.displayPath,Texture::ColorSpace::AssetDefault);
            if(file.thumbnail)file.Icon=file.thumbnail.get();
        }

		m_DirectoryCache.push_back(std::move(file));
    };
    try{
        if(m_project){
            for(const auto& item:std::filesystem::recursive_directory_iterator(s_GameAssetPath,std::filesystem::directory_options::skip_permission_denied))add(item);
        }else for(const auto& item:std::filesystem::directory_iterator(m_CurrentDirectory))add(item);
    }catch(const std::filesystem::filesystem_error&){m_CurrentDirectory=s_GameAssetPath;}
    std::sort(m_DirectoryCache.begin(),m_DirectoryCache.end(),[](const CachedFile& a,const CachedFile& b){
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
            if(ImGui::IsItemHovered()){
                ImGui::BeginTooltip();
                ImGui::TextUnformatted(file.displayPath.c_str());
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
                if(!file.IsDirectory && file.Icon!=m_pSceneIcon && ImGui::MenuItem("Move or rename...")){
                    m_moving=file.Path;m_moveError.clear();
                    auto path=file.Path.lexically_relative(s_GameAssetPath).generic_string();
                    strncpy_s(m_target,sizeof(m_target),path.c_str(),_TRUNCATE);
                }
                if(ImGui::MenuItem("Copy asset path")) ImGui::SetClipboardText(file.Path.string().c_str());
                if(file.Icon==m_pMeshIcon && ImGui::MenuItem("Place in scene"))Shelf::Drop(file.Path);
                if(ImGui::MenuItem("Delete..."))m_delete=file.Path;
				ImGui::EndPopup();
			}

			// Navigation
			if (navigate)
			{
				if (file.IsDirectory)
				{
					m_CurrentDirectory = file.Path;
                    m_search.Clear();m_project=false;m_type=0;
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
		m_CurrentDirectory = parentNode.FullPath;
        m_project=false;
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