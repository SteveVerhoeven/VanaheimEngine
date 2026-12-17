#pragma once
#include <filesystem>
class Scene;
namespace Shelf
{
    void Drop(const std::filesystem::path& path,float u=-1.f,float v=-1.f);
    void Tick(Scene& scene);
    void Draw();
    void Smoke(Scene& scene);
}
