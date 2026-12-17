#pragma once
#include <DirectXMath.h>
struct Vertex_Input
{
	DirectX::XMFLOAT3 Position{};
	DirectX::XMFLOAT3 Color{};
	DirectX::XMFLOAT2 UV{};
	DirectX::XMFLOAT3 InstancePos{};
	DirectX::XMFLOAT4 InstanceLengthV1{};
	DirectX::XMFLOAT4 InstanceLengthV2{};
	DirectX::XMFLOAT3 Normal{ 0.f, 1.f, 0.f };

	bool operator==(const Vertex_Input& v)
	{
		if (v.Position.x == Position.x &&
			v.Position.y == Position.y &&
			v.Position.z == Position.z)
			return true;
		return false;
	}
};
