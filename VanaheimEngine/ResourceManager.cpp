#include "VanaheimPCH.h"
#include "ResourceManager.h"

#include "Mesh.h"
#include "Line.h"
#include "Material.h"
#include "Texture.h"
#include "Graphics.h"
#include <algorithm>

ResourceManager::ResourceManager()
				: m_p3DMeshes(std::vector<MeshData*>())
				, m_p3DMaterials(std::vector<MaterialData*>())
				, m_pTextures(std::vector<TextureData*>())
				, m_MeshFreeId()
				, m_MaterialFreeId()
				, m_TextureFreeId()
{}
ResourceManager::~ResourceManager()
{
	ClearResources(false);
}

void ResourceManager::Initialize()
{}

Mesh* ResourceManager::Load3DMesh(const std::string& name, const std::string& path)
{
	int meshID{};
	// Check if the Mesh exists already and return the id if it does
	if (MeshAlreadyParsed(name, meshID))
	{
		Mesh* pMesh{ dynamic_cast<Mesh*>(m_p3DMeshes[meshID]->pMesh) };

		// Check if the instance counter is on 0 if so set to 1 to start
		if (pMesh->GetAmountInstances() <= 0)
			pMesh->IncrementInstanceCount();

		pMesh->IncrementInstanceCount();
		return pMesh;
	}

	// If it does not exist
	Mesh* pMesh{ new Mesh(path) };
	pMesh->Initialize();

	// Store the mesh
	MeshData* pMeshData{ new MeshData() };
	pMeshData->ID = GetFreeMeshID();
	pMeshData->name = name;
	pMeshData->pMesh = pMesh;
	m_p3DMeshes.push_back(pMeshData);

	// Return the pointer to the mesh
	return pMesh;
}
Mesh_Base* ResourceManager::Load3DMesh(Mesh_Base* pMesh, GameObject* pParentGO)
{
	int meshID{};
	// Check if the Mesh exists already and return the id if it does
	if (MeshAlreadyLoaded(pMesh, meshID))
	{
		Line* pLine{ dynamic_cast<Line*>(pMesh) };
		if (pLine)
		{
			Line* pTempLine{ dynamic_cast<Line*>(m_p3DMeshes[meshID]->pMesh) };
			pTempLine->StoreLengthsFromInstances(pLine->GetLength());
			pTempLine->StorePositionsFromInstances(pParentGO->GetComponent<TransformComponent>()->GetWorldPosition());
		}

		DELETE_POINTER(pLine);

		pMesh = m_p3DMeshes[meshID]->pMesh;

		// Check if the instance counter is on 0 if so set to 1 to start
		if (pMesh->GetAmountInstances() <= 0)
			pMesh->IncrementInstanceCount();

		pMesh->IncrementInstanceCount();
		return nullptr;
		//return pMesh;
	}

	// Store the mesh
	MeshData* pMeshData{ new MeshData() };
	pMeshData->ID = GetFreeMeshID();
	pMeshData->name = "";
	pMeshData->pMesh = pMesh;
	m_p3DMeshes.push_back(pMeshData);

	dynamic_cast<Line*>(pMeshData->pMesh)->StorePositionsFromInstances(pParentGO->GetComponent<TransformComponent>()->GetWorldPosition());

	// Return the pointer to the mesh
	return pMesh;
}
Texture* ResourceManager::LoadTexture(const std::string& filePath, const bool isEditorResource)
{
	std::ifstream myFile{};
	myFile.open(filePath);
	if(!myFile.is_open())
		LOG_FATAL("Texture file path does not exist!!!");

	int textureID{};
	if (TextureAlreadyLoaded(filePath, textureID))
		return m_pTextures[textureID]->pTexture;

	// If it does not exist
	Texture* pTexture{ new Texture(filePath, isEditorResource) };

	// Store the texture
	TextureData* pTextureData{ new TextureData() };
	pTextureData->ID = GetFreeTextureID();
	pTextureData->filePath = filePath;
	pTextureData->pTexture = pTexture;
	m_pTextures.push_back(pTextureData);

	// Return the pointer to the texture
	return pTexture;
}

void ResourceManager::Store3DMesh(Mesh* pMesh, const std::string& name)
{
	// Store the mesh
	MeshData* pMeshData{ new MeshData() };
	pMeshData->ID = GetFreeMeshID();
	pMeshData->name = name;
	pMeshData->pMesh = pMesh;
	m_p3DMeshes.push_back(pMeshData);
}

bool ResourceManager::MeshAlreadyParsed(const std::string& newName, int& meshID)
{
	// Check if the map for 3D meshes is empty
	if (m_p3DMeshes.empty())
		return false;

	// Check if you find the name in the map
	auto result{ std::find_if(m_p3DMeshes.begin(), m_p3DMeshes.end(), [&](MeshData* pMeshData)
	{
		if (pMeshData->name == newName)
		{
			meshID = static_cast<int>(std::find(m_p3DMeshes.begin(), m_p3DMeshes.end(), pMeshData) - m_p3DMeshes.begin());
			return true;
		}
		return false;
	}) };

	// Did you find the mesh already of not
	if (result != m_p3DMeshes.end())
		return true;
	return false;
}
bool ResourceManager::MeshAlreadyLoaded(Mesh_Base* pMeshBase, int& meshID)
{
	// Check if the map for 3D meshes is empty
	if (m_p3DMeshes.empty())
		return false;

	// Check if you find the name in the map
	auto result{ std::find_if(m_p3DMeshes.begin(), m_p3DMeshes.end(), [&](MeshData* pMeshData)
	{
		Line* pLine{ dynamic_cast<Line*>(pMeshData->pMesh) };
		Line* pLineTest{ dynamic_cast<Line*>(pMeshBase) };
		Mesh* pMesh{ dynamic_cast<Mesh*>(pMeshData->pMesh) };
		Mesh* pMeshTest{ dynamic_cast<Mesh*>(pMeshBase) };

		if (pLine && pLineTest && pLine->GetLineType() == pLineTest->GetLineType())
		{
			meshID = static_cast<int>(std::find(m_p3DMeshes.begin(), m_p3DMeshes.end(), pMeshData) - m_p3DMeshes.begin());
			return true;
		}
		if (pMesh && pMesh == pMeshTest)
		{
			meshID = static_cast<int>(std::find(m_p3DMeshes.begin(), m_p3DMeshes.end(), pMeshData) - m_p3DMeshes.begin());
			return true;
		}
		return false;
	}) };

	// Did you find the mesh already of not
	if (result != m_p3DMeshes.end())
		return true;

	return false;
}
bool ResourceManager::MaterialAlreadyLoaded(const Material* material_in, int& materialID)
{
	// Check if the map for materials is empty
	if (m_p3DMaterials.empty())
		return false;

	// Check if you find the name in the map
	auto result{ std::find_if(m_p3DMaterials.begin(), m_p3DMaterials.end(), [&](MaterialData* pMaterialData)
	{
		if (pMaterialData->pMaterial == material_in ||
            (!material_in->IsInstance() && !pMaterialData->pMaterial->IsInstance() &&
             typeid(*material_in) == typeid(*pMaterialData->pMaterial) && pMaterialData->name == material_in->GetName()))
		{
			materialID = static_cast<int>(std::find(m_p3DMaterials.begin(), m_p3DMaterials.end(), pMaterialData) - m_p3DMaterials.begin());
			return true;
		}
		return false;
	}) };
		
	// Did you find the material already of not
	if (result != m_p3DMaterials.end())
		return true;
	
	return false;
}
bool ResourceManager::TextureAlreadyLoaded(const std::string& filePath, int& textureID)
{
	// Check if the map for 3D meshes is empty
	if (m_pTextures.empty())
		return false;

	// Check if you find the filepath in the map
	auto result{ std::find_if(m_pTextures.begin(), m_pTextures.end(), [&](TextureData* pTextureData)
	{ 
			if (pTextureData->filePath == filePath)
			{
				textureID = static_cast<int>(std::find(m_pTextures.begin(), m_pTextures.end(), pTextureData) - m_pTextures.begin());
				return true;
			}
			return false;
	}) };

	// Did you find the texture already of not
	if (result != m_pTextures.end())
		return true;
	return false;
}

// Keep editor icons alive while replacing the successfully loaded scene.
void ResourceManager::AppendSceneResources(ResourceManager& staged)
{
    m_p3DMeshes.reserve(m_p3DMeshes.size()+staged.m_p3DMeshes.size());
    m_p3DMaterials.reserve(m_p3DMaterials.size()+staged.m_p3DMaterials.size());
    m_pTextures.reserve(m_pTextures.size()+staged.m_pTextures.size());
    auto append=[](auto& target,auto& source,int& next){
        for(auto* item:source){item->ID=next++;target.push_back(item);}
        source.clear();
    };
    append(m_p3DMeshes,staged.m_p3DMeshes,m_MeshFreeId);
    append(m_p3DMaterials,staged.m_p3DMaterials,m_MaterialFreeId);
    append(m_pTextures,staged.m_pTextures,m_TextureFreeId);
}

void ResourceManager::AdoptSceneResources(ResourceManager& staged)
{
    m_pTextures.reserve(m_pTextures.size()+staged.m_pTextures.size());
    ClearResources(true);
    m_p3DMeshes.swap(staged.m_p3DMeshes);
    m_p3DMaterials.swap(staged.m_p3DMaterials);
    m_MeshFreeId = staged.m_MeshFreeId;
    m_MaterialFreeId = staged.m_MaterialFreeId;
    for (auto* entry : staged.m_pTextures)
    {
        entry->ID = m_TextureFreeId++;
        m_pTextures.push_back(entry);
    }
    staged.m_pTextures.clear();
}

void ResourceManager::ResetInstancedMeshes()
{
	for (MeshData* pMeshData : m_p3DMeshes)
		pMeshData->pMesh->SetIsRendered(false);
}

void ResourceManager::ClearResources(const bool keepEditorResources)
{
	for(MeshData* pMeshData : m_p3DMeshes)
		DELETE_POINTER(pMeshData);
	for(MaterialData* pMaterialData : m_p3DMaterials)
		DELETE_POINTER(pMaterialData);

	m_p3DMeshes.clear();
	m_p3DMaterials.clear();

	m_MaterialFreeId = 0;
	m_MeshFreeId = 0;

	if(keepEditorResources)
	{
		m_pTextures.erase(std::remove_if(m_pTextures.begin(), m_pTextures.end(), [&](TextureData* pTextureData)
		{
			if(pTextureData->pTexture->GetIsEditorResource() == false)
			{
				DELETE_POINTER(pTextureData);
				return true;
			}
			return false;
		}), m_pTextures.end());

		m_TextureFreeId = static_cast<int>(m_pTextures.size());
	}
	else
	{
		for(TextureData* pTextureData : m_pTextures)
		{
			DELETE_POINTER(pTextureData);
		}	

		m_pTextures.clear();
	}
	
}

void ResourceManager::RemoveMesh(Mesh* pMesh)
{
	// Check if you find the name in the map
	std::vector<MeshData*>::iterator result{ std::find_if(m_p3DMeshes.begin(), m_p3DMeshes.end(), [&](MeshData* pMeshData)
	{
		if(pMeshData->pMesh == pMesh)
		{
			return true;
		}
		return false;
	}) };

	// Did you find the mesh already of not
	if(result != m_p3DMeshes.end())
	{
		MeshData* pMeshData = *result;
		m_p3DMeshes.erase(result);
		DELETE_POINTER(pMeshData);
	}
}
void ResourceManager::RemoveMaterial(Material* pMaterial)
{
	// Check if you find the name in the map
	auto result{ std::find_if(m_p3DMaterials.begin(), m_p3DMaterials.end(), [&](MaterialData* pMaterialData)
	{
		if(pMaterialData->pMaterial == pMaterial)
		{
			return true;
		}
		return false;
	}) };

	// Did you find the material already of not
	if(result != m_p3DMaterials.end())
	{
		MaterialData* pMaterialData = *result;
		m_p3DMaterials.erase(result);
		DELETE_POINTER(pMaterialData);
	}
}