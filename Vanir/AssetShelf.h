#pragma once
#include <filesystem>
class Scene;
class AssetCatalog;
namespace Shelf
{
    void Drop(const std::filesystem::path& path,float u=-1.f,float v=-1.f);
    bool MoveAsset(AssetCatalog& catalog,const std::filesystem::path& path,const std::filesystem::path& destination);
    bool References(const std::filesystem::path& path);
    void Tick(Scene& scene);
    void Draw();
    void Smoke(Scene& scene);
}
