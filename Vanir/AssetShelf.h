#pragma once
#include <filesystem>
class Scene;
namespace Shelf
{
    void Drop(const std::filesystem::path& path);
    void Tick(Scene& scene);
    void Draw();
    void Smoke(Scene& scene);
}
