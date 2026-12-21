#pragma once
#include "UI.h"
#include "MeshPreview.h"
#include "AssetCatalog.h"
#include <memory>
#include <filesystem> // C++17

class Texture;
enum State_Flags
{
	IDLE = 0,
	DELETE_NODE = 1 << 0,
	IS_DIRECTORY = 1 << 1,
	IS_OPEN = 1 << 2,
};
DEFINE_ENUM_FLAG_OPERATORS(State_Flags)
struct DirectoryNode
{
	State_Flags StateFlags;
	std::string FullPath;
	std::string FileName;
	std::vector<DirectoryNode> Children;
	
	DirectoryNode* FindNodeByFileName(const std::string& fileName, std::vector<DirectoryNode*>& pDirectoryNodesToChange)
	{
		DirectoryNode* node{nullptr};

		if(fileName != FileName)
		{
			size_t nbrOfChildren{ Children.size() };
			for(size_t i{}; i < nbrOfChildren; ++i)
			{
				node = Children[i].FindNodeByFileName(fileName, pDirectoryNodesToChange);
				if(node != nullptr)
				{
					pDirectoryNodesToChange.push_back(&Children[i]);
					pDirectoryNodesToChange.push_back(this);
					break;
				}
			}
		}
		else
			node = this;

		return node;
	}
	
	// Flags
	void AddFlags(const State_Flags& flags)
	{
		StateFlags |= flags;
	}
	bool HasFlag(const State_Flags& flag) const
	{
		return (StateFlags & flag);
	}
	void RemoveFlag(const State_Flags& flag)
	{
		StateFlags &= ~flag;
	}

	bool hasDirectoriesInChildren() const
	{
		for(const DirectoryNode& dn : Children)
			if(dn.HasFlag(State_Flags::IS_DIRECTORY))
				return true;

		return false;
	}

	// DeleteNode
	void UpdateDirectoryNodesMarkedDelete()
	{
		std::vector<size_t> indices{};

		const size_t nbrOfChildren{ Children.size() };
		for(size_t i{}; i < nbrOfChildren; ++i)
		{
			if(Children[i].HasFlag(State_Flags::DELETE_NODE))
				indices.emplace_back(i);
			else
				Children[i].UpdateDirectoryNodesMarkedDelete();
		}
		
		const size_t nbrOfIndices{ indices.size() };
		for(size_t j{}; j < nbrOfIndices; ++j)
			Children.erase(Children.begin() + indices[j]);
	}
};

struct CachedFile
{
    std::shared_ptr<Texture> thumbnail;
    std::string displayPath;
    unsigned long long id=0,bytes=0;
	std::string FileName;
	std::filesystem::path Path;
	bool IsDirectory;
	Texture* Icon; // Pointer to one of the pre-loaded icons
};

class ContentBrowserUI final : public UI
{
public:
	ContentBrowserUI();
	~ContentBrowserUI() = default;

	void Initialize(const Vanir& vEditor) override;
	void Update() override;
	void FixedUpdate() override;
	void ShowWindow() override;
    void SmokeBrowser(int frame);

private:
	bool m_UIChanged;
    Preview::Cache m_previews;
    ImGuiTextFilter m_search;
    int m_type=0;
    int cachedTab=-1;
    AssetCatalog catalog;
    std::vector<std::string> missingAssets;
    bool showMissing=false;
    bool indexed=false,bySize=false;
    std::string collection;
    std::vector<std::filesystem::path> backward,forward;
    std::filesystem::path details;
    std::vector<std::string> references;
    char tag[100]{};
    void Navigate(const std::filesystem::path& path);
    void InspectAsset(const std::filesystem::path& path);
    std::filesystem::path m_delete,m_moving;
    char m_target[512]{};
    bool m_treeDirty=true;
    std::string m_moveError;
	std::filesystem::path m_CurrentDirectory;

	// Pre-loaded icons
	Texture* m_pDirectoryIcon;
	Texture* m_pFileIcon;
	Texture* m_pSceneIcon;
	Texture* m_pMeshIcon;

	DirectoryNode m_RootNode;
	std::vector<CachedFile> m_DirectoryCache;

	void Draw();
	void DrawBackButton();
	void DrawFolderHierarchy();
	void DrawFoldersAndFiles(const float rowHeight);
	void DrawSliders(float& padding, float& thumbnailSize, const float rowHeight);

	Texture* ChooseWhichIcon(const std::filesystem::directory_entry& entry);
	void DragDrop(const std::filesystem::path& relativePath);
	void RefreshCache();

	DirectoryNode CreateDirectryNodeTreeFromPath(const std::filesystem::path& rootPath);
	void RecursivelyAddDirectoryNodes(DirectoryNode& parentNode, std::filesystem::directory_iterator directoryIterator);
	void AddDirectory(DirectoryNode& parentNode, const std::filesystem::directory_entry& entry);
	void RecursivelyDisplayDirectoryNode(DirectoryNode& parentNode);
};