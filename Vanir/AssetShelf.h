#pragma once
#include <filesystem>
class Scene;
namespace Shelf
{
    void Drop(const std::filesystem::path& path,float u=-1.f,float v=-1.f);
    bool MoveAsset(const std::filesystem::path& path,const std::filesystem::path& destination);
    void Tick(Scene& scene);
    void Draw();
    void Smoke(Scene& scene);
}
