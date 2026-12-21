#pragma once
#include <filesystem>
namespace PrefabPanel {
    inline bool open=false;
    void Place(const std::filesystem::path& path,const DirectX::XMFLOAT3& position);
    void Draw();
    void Smoke(int frame);
}
