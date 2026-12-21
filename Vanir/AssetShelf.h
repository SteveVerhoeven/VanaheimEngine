#pragma once
#include <filesystem>
#include <DirectXMath.h>
struct ImVec2;
class Scene;
class AssetCatalog;
namespace Shelf
{
    DirectX::XMFLOAT3 Placement(float u,float v);
    void Drop(const std::filesystem::path& path,float u=-1.f,float v=-1.f);
    bool MoveAsset(AssetCatalog& catalog,const std::filesystem::path& path,const std::filesystem::path& destination);
    bool References(const std::filesystem::path& path);
    void PickBrush(const std::filesystem::path& path);
    void BrushPanel();
    extern ImVec2 smokeSource,smokeTarget;
    void BrushSmoke(int frame);
    void BrushInput(int next);
    bool BrushViewport(ImVec2 origin,ImVec2 size,bool hovered);
    void Tick(Scene& scene);
    void Draw();
    void Smoke(Scene& scene);
}
