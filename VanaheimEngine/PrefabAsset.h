#pragma once
#include <filesystem>
#include <string>

class Scene;
class GameObject;
namespace PrefabAsset {
    // Surface presets retain their existing importer. Hierarchy assets use
    // scene components and the same staged validation as branch paste.
    bool IsHierarchy(const std::filesystem::path& path);
    void Publish(Scene& scene,GameObject& root,const std::filesystem::path& path,bool replace);
    GameObject* Instantiate(Scene& scene,const std::filesystem::path& path,
                            GameObject* previous=nullptr,bool revert=false);
}
