#pragma once

#include "Dx11Provenance.h"
#include <d3d11.h>
#include <dxgi.h>
#include <wrl/client.h>
#include <fstream>
#include <string>

namespace Dx11Provenance {
inline bool ReportEnabled()
{
    char flag[2]{};
    return GetEnvironmentVariableA("VANAHEIM_DX11_ADAPTER_REPORT", flag, 2) == 1 && flag[0] == '1';
}

inline std::string Utf8Description(const wchar_t* description)
{
    const int bytes = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, description,
        -1, nullptr, 0, nullptr, nullptr);
    if (bytes <= 1) return {};
    std::string result(static_cast<std::size_t>(bytes), '\0');
    if (!WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, description,
        -1, result.data(), bytes, nullptr, nullptr)) return {};
    result.pop_back(); // Remove the terminator, not a byte of the UTF-8 description.
    return result;
}

inline void WriteJsonString(std::ostream& out, const std::string& value)
{
    constexpr char hex[] = "0123456789abcdef";
    out << '"';
    for (char raw : value) {
        const auto ch = static_cast<unsigned char>(raw);
        if (ch == '"' || ch == '\\') out << '\\' << static_cast<char>(ch);
        else if (ch < 32) out << "\\u00" << hex[ch >> 4] << hex[ch & 15];
        else out << static_cast<char>(ch);
    }
    out << '"';
}

inline void WriteReport(ID3D11Device* device, Request requested, bool fallback, HRESULT result)
{
    if (!ReportEnabled()) return;
    try {
        using Microsoft::WRL::ComPtr;
        const bool created = SUCCEEDED(result) && device;
        const Request selectedRequest = fallback ? Request::Warp : requested;
        AdapterFlag observed = AdapterFlag::Unknown;
        DXGI_ADAPTER_DESC1 desc{};
        if (created) {
            ComPtr<IDXGIDevice> dxgiDevice;
            ComPtr<IDXGIAdapter> adapter;
            ComPtr<IDXGIAdapter1> adapter1;
            if (SUCCEEDED(device->QueryInterface(IID_PPV_ARGS(dxgiDevice.GetAddressOf()))) &&
                SUCCEEDED(dxgiDevice->GetAdapter(adapter.GetAddressOf())) &&
                SUCCEEDED(adapter.As(&adapter1)) &&
                SUCCEEDED(adapter1->GetDesc1(&desc))) {
                observed = (desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) ?
                    AdapterFlag::Software : AdapterFlag::NonSoftware;
            }
        }

        const Classification kind = Classify(created, selectedRequest, observed);
        const auto pid = GetCurrentProcessId();
        std::ofstream out("dx11-adapter-provenance-" + std::to_string(pid) + ".json",
            std::ios::binary | std::ios::trunc);
        if (!out) {
            OutputDebugStringA("Vanir: could not open the opt-in DX11 provenance report.\n");
            return;
        }
        out << "{\n  \"schema\": 1,\n  \"pid\": " << pid
            << ",\n  \"requested_driver\": \"" << (requested == Request::Warp ? "warp" : "hardware")
            << "\",\n  \"final_driver_request\": \"" << (selectedRequest == Request::Warp ? "warp" : "hardware")
            << "\",\n  \"device_created\": " << (created ? "true" : "false")
            << ",\n  \"fallback_attempted\": " << (fallback ? "true" : "false")
            << ",\n  \"dxgi_adapter_observed\": " << (observed != AdapterFlag::Unknown ? "true" : "false")
            << ",\n  \"dxgi_adapter_software\": ";
        if (observed == AdapterFlag::Unknown) out << "null";
        else out << (observed == AdapterFlag::Software ? "true" : "false");
        out << ",\n  \"classification\": \"" << Name(kind)
            << "\",\n  \"adapter_description\": ";
        const std::string description = kind == Classification::Hardware ?
            Utf8Description(desc.Description) : std::string{};
        if (description.empty()) out << "null";
        else WriteJsonString(out, description);
        out << ",\n  \"driver_version\": null\n}\n";
        out.flush();
        if (!out) OutputDebugStringA("Vanir: failed writing the opt-in DX11 provenance report.\n");
    } catch (...) {
        // A diagnostic failure must not change success, fallback, or normal startup.
        OutputDebugStringA("Vanir: could not write the opt-in DX11 provenance report.\n");
    }
}
}
