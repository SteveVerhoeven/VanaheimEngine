#pragma once
#include <filesystem>
#include <memory>
namespace Skeletal { struct Rig; }
#include <vector>
#include <string>
#include <DirectXMath.h>
class GameObject;
class Scene;
#include "VertexInput.h"

namespace Assets
{
    namespace fs = std::filesystem;
    struct Part
    {
        std::vector<Vertex_Input> vertices;
        std::shared_ptr<const Skeletal::Rig> rig;
        std::vector<uint32_t> indices;
        std::string name, base, mr, normal;
        std::vector<DirectX::XMFLOAT4> scatter;
        unsigned coarseIndices=0;
        bool water=false, grid=false;
        float roughness=.8f, metal=0, opacity=1, emission=0, weathering=0;
    };
    struct Package
    {
        std::vector<Part> parts;
        std::vector<fs::path> dependencies;
    };
    // CPU-only. No scene pointers or graphics context on worker threads.
    Package Decode(const fs::path& path);
    GameObject* Place(Scene& scene,const Part& part,DirectX::XMFLOAT3 position);
    bool Replace(GameObject& object,const Part& part);
}
