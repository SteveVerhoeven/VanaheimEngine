#include "VanaheimPCH.h"
#include "OBJParser.h"
#include <filesystem>

// .vemeta3 was written by Win32. Both counts are little-endian 32-bit words.
static_assert(sizeof(Vertex_Input) == 88, "Changing the vertex layout needs a new cache version");

struct VertexCheck
{
	bool found{ false };
	int foundIndex{ -1 };
	Vertex_Input vertexToCheck;
};

void OBJParser::LoadOBJModel(const std::string& filePath, std::vector<Vertex_Input>& vBuffer, std::vector<uint32_t>& iBuffer)
{
	std::string filePathCopy{ filePath };
	filePathCopy.append(".vemeta3");

	if (CheckMeshFileExisting(filePathCopy))
	{
		ReadMeshMetaData(filePathCopy, vBuffer, iBuffer);
	}
	else
	{
		ConvertOBJtoBIN(filePath);
		ReadMeshMetaData(filePathCopy, vBuffer, iBuffer);
	}
}

void OBJParser::ConvertOBJtoBIN(const std::string& filePath)
{
	std::string filePathCopy{ filePath };
	const std::string binFilePath{ filePathCopy.append(".vemeta3") };

	// Load OBJ into buffers (Vertex & Index)
	std::vector<Vertex_Input> vBuffer{};
	std::vector<uint32_t> iBuffer{};
	LoadModel("name", filePath, vBuffer, iBuffer);

	// Convert OBJ to BIN format
	ConvertToBinFormat(binFilePath, vBuffer, iBuffer);
}

void OBJParser::ReadMeshMetaData(const std::string& filePath, std::vector<Vertex_Input>& vBuffer, std::vector<uint32_t>& iBuffer)
{
	std::ifstream wf(filePath, std::ios::binary);
	if (!wf)
	{
		std::cout << "Cannot open file!" << std::endl;
		return;
	}

	// Read in vertex number
	uint32_t vertexCount{};
	wf.read((char*)&vertexCount, sizeof(vertexCount));

	// Create a vBuffer and reserver the correct amount
	if (!wf || vertexCount > 10000000u) return;
	vBuffer.reserve(vertexCount);

	// Read in all the vertices
	Vertex_Input vertex{};
	for (size_t v = 0; v < vertexCount; ++v)
	{
		if (!wf.read((char*)&vertex, sizeof(Vertex_Input))) { vBuffer.clear(); return; }
		vBuffer.emplace_back(vertex);
	}

	// Read in index number
	uint32_t indexCount{};
	wf.read((char*)&indexCount, sizeof(indexCount));

	// Create a iBuffer and reserver the correct amount
	if (!wf || indexCount > 30000000u) { vBuffer.clear(); return; }
	iBuffer.reserve(indexCount);

	// Read in all the indices
	uint32_t index{};
	for (size_t i = 0; i < indexCount; ++i)
	{
		if (!wf.read((char*)&index, sizeof(uint32_t)) || index >= vertexCount) { vBuffer.clear(); iBuffer.clear(); return; }
		iBuffer.emplace_back(index);
	}
}

bool OBJParser::CheckMeshFileExisting(const std::string& binFilePath) const
{ return std::filesystem::exists(binFilePath); }

void OBJParser::LoadModel(const std::string& givenName, const std::string& filePath, std::vector<Vertex_Input>& vBuffer, std::vector<uint32_t>& iBuffer)
{
	std::vector<DirectX::XMFLOAT3> positions;
	std::vector<DirectX::XMFLOAT3> normals;
	std::vector<DirectX::XMFLOAT2> UVs;

	std::string name = givenName;

	std::ifstream in(filePath, std::ios::in);
	if (!in)
	{
		std::cout << ("Model \"" + filePath + "\" does not exist.");
		return;
	}

	Vertex_Input vert0{};
	Vertex_Input vert1{};
	Vertex_Input vert2{};

	VertexCheck vCheck1{};
	VertexCheck vCheck2{};
	VertexCheck vCheck3{};

	std::string line;
	while (getline(in, line))
	{
		if (line.substr(0, 1) == "#" || line.substr(0, 1) == "")
			continue;

		if (line.substr(0, 2) == "v ")
		{
			std::istringstream s{ line.substr(2) };
			DirectX::XMFLOAT3 v{};
			s >> v.x >> v.y >> v.z;
			positions.push_back(DirectX::XMFLOAT3{ v.x, v.y, -v.z });
		}
		else if (line.substr(0, 2) == "vt")
		{
			std::istringstream s(line.substr(2));
			DirectX::XMFLOAT2 v{};
			s >> v.x >> v.y;
			UVs.push_back(DirectX::XMFLOAT2(v.x, 1 - v.y));

			/* Calculation is happening with the Y component on the bottom
			*  So "1 - uv.y" is to convert from OBJ parser uv to the UV used in the rasterizer
			* --------------------------------------------------------------------------------
			*	             UV space rasterizer	   --		UV space OBJ-parser
			*                 [0, 1]---[1, 1]                     [0, 0]---[1, 0]
			*                  ||       ||	                       ||       ||
			*                  ||       ||	                       ||       ||
			*                 [0, 0]---[1, 0]                     [0, 1]---[1, 1]
			* --------------------------------------------------------------------------------
			*/
		}
		else if (line.substr(0, 2) == "vn")
		{
			std::istringstream s(line.substr(2));
			DirectX::XMFLOAT3 v{};
			s >> v.x >> v.y >> v.z;
			normals.push_back(DirectX::XMFLOAT3{ v.x, v.y, -v.z });
		}
		else if (line.substr(0, 2) == "f ")
		{
			std::istringstream s(line.substr(2));
			uint32_t v1{}, v2{}, v3{};
			uint32_t vt1{}, vt2{}, vt3{};
			uint32_t vn1{}, vn2{}, vn3{};
			char slash{};
			if (!(s >> v1 >> slash >> vt1 >> slash >> vn1
			  >> v2 >> slash >> vt2 >> slash >> vn2
			  >> v3 >> slash >> vt3 >> slash >> vn3))
				continue;
			if (!v1 || !v2 || !v3 || v1 > positions.size() || v2 > positions.size() || v3 > positions.size())
				continue;
			if (!vt1 || !vt2 || !vt3 || vt1 > UVs.size() || vt2 > UVs.size() || vt3 > UVs.size()) continue;
			if (!vn1 || !vn2 || !vn3 || vn1 > normals.size() || vn2 > normals.size() || vn3 > normals.size()) continue;
			vert0.Normal = normals[vn1 - 1];
			vert1.Normal = normals[vn2 - 1];
			vert2.Normal = normals[vn3 - 1];
			vert0.UV = UVs[vt1 - 1];
			vert1.UV = UVs[vt2 - 1];
			vert2.UV = UVs[vt3 - 1];
			vCheck1 = VertexCheck{};
			vCheck2 = VertexCheck{};
			vCheck3 = VertexCheck{};

			vert0.Position  = DirectX::XMFLOAT3{ positions[--v1] };
			vert0.Color		= DirectX::XMFLOAT3{ 1.f, 0.f, 0.f };

			vert1.Position	= DirectX::XMFLOAT3{ positions[--v2] };
			vert1.Color		= DirectX::XMFLOAT3{ 0.f, 0.f, 1.f };

			vert2.Position	= DirectX::XMFLOAT3{ positions[--v3] };
			vert2.Color		= DirectX::XMFLOAT3{ 0.f, 1.f, 0.f };

			vCheck1.vertexToCheck = vert0;
			vCheck2.vertexToCheck = vert1;
			vCheck3.vertexToCheck = vert2;

			checkVertexExists(vCheck1, vCheck2, vCheck3, vBuffer);
			{
				if (!vCheck1.found)
				{
					vBuffer.push_back(vert0);
					iBuffer.push_back((uint32_t)vBuffer.size() - 1);
				}
				else
				{
					iBuffer.push_back((uint32_t)vCheck1.foundIndex);
				}
				if (!vCheck2.found)
				{
					vBuffer.push_back(vert1);
					iBuffer.push_back((uint32_t)vBuffer.size() - 1);
				}
				else
				{
					iBuffer.push_back((uint32_t)vCheck2.foundIndex);
				}
				if (!vCheck3.found)
				{
					vBuffer.push_back(vert2);
					iBuffer.push_back((uint32_t)vBuffer.size() - 1);
				}
				else
				{
					iBuffer.push_back((uint32_t)vCheck3.foundIndex);
				}
			}
		}
	}

	std::cout << ("Model \"" + name + "\" parsed & loaded in vBuffer, iBuffer. \n");
}

void OBJParser::checkVertexExists(VertexCheck& vCheck0, VertexCheck& vCheck1, VertexCheck& vCheck2, std::vector<Vertex_Input>& vBuffer)
{
	for (size_t i{}; i < vBuffer.size(); ++i)
	{
		if (!vCheck0.found && vBuffer[i] == vCheck0.vertexToCheck && vBuffer[i].UV.x == vCheck0.vertexToCheck.UV.x && vBuffer[i].UV.y == vCheck0.vertexToCheck.UV.y && vBuffer[i].Normal.x == vCheck0.vertexToCheck.Normal.x && vBuffer[i].Normal.y == vCheck0.vertexToCheck.Normal.y && vBuffer[i].Normal.z == vCheck0.vertexToCheck.Normal.z)
		{
			vCheck0.found = true;
			vCheck0.foundIndex = (int)i;
		}
		if (!vCheck1.found && vBuffer[i] == vCheck1.vertexToCheck && vBuffer[i].UV.x == vCheck1.vertexToCheck.UV.x && vBuffer[i].UV.y == vCheck1.vertexToCheck.UV.y && vBuffer[i].Normal.x == vCheck1.vertexToCheck.Normal.x && vBuffer[i].Normal.y == vCheck1.vertexToCheck.Normal.y && vBuffer[i].Normal.z == vCheck1.vertexToCheck.Normal.z)
		{
			vCheck1.found = true;
			vCheck1.foundIndex = (int)i;
		}
		if (!vCheck2.found && vBuffer[i] == vCheck2.vertexToCheck && vBuffer[i].UV.x == vCheck2.vertexToCheck.UV.x && vBuffer[i].UV.y == vCheck2.vertexToCheck.UV.y && vBuffer[i].Normal.x == vCheck2.vertexToCheck.Normal.x && vBuffer[i].Normal.y == vCheck2.vertexToCheck.Normal.y && vBuffer[i].Normal.z == vCheck2.vertexToCheck.Normal.z)
		{
			vCheck2.found = true;
			vCheck2.foundIndex = (int)i;
		}

		if (vCheck0.found && vCheck1.found && vCheck2.found)
			break;
	}
}

void OBJParser::ConvertToBinFormat(const std::string& filePath, const std::vector<Vertex_Input>& vBuffer, const std::vector<uint32_t>& iBuffer)
{
	if (vBuffer.size() > 10000000u || iBuffer.size() > 30000000u) return;
	std::ofstream wf(filePath, std::ios::binary);
	if (!wf)
	{
		std::cout << "Cannot open file!" << std::endl;
		return;
	}

	const auto vBufferSize = static_cast<uint32_t>(vBuffer.size());
	wf.write((char*)&vBufferSize, sizeof(vBufferSize));
	for (size_t vertex = 0; vertex < vBufferSize; ++vertex)
	{
		wf.write((char*)&vBuffer[vertex], sizeof(Vertex_Input));
	}

	const auto iBufferSize = static_cast<uint32_t>(iBuffer.size());
	wf.write((char*)&iBufferSize, sizeof(iBufferSize));
	for (size_t index = 0; index < iBufferSize; ++index)
	{
		wf.write((char*)&iBuffer[index], sizeof(uint32_t));
	}
}