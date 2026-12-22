#pragma once

// Keep the classification independent of Windows for conservative unit testing.
namespace Dx11Provenance {
enum class Request { Hardware, Warp };
enum class AdapterFlag { Unknown, NonSoftware, Software };
enum class Classification { Unknown, Hardware, Software };

constexpr Classification Classify(bool created, Request requested, AdapterFlag actual)
{
    if (!created || actual == AdapterFlag::Unknown) return Classification::Unknown;
    if (actual == AdapterFlag::Software) return Classification::Software;
    // A non-software descriptor during a WARP request is contradictory, not proof.
    return requested == Request::Hardware ? Classification::Hardware : Classification::Unknown;
}

constexpr const char* Name(Classification value)
{
    switch (value) {
    case Classification::Hardware: return "hardware";
    case Classification::Software: return "software";
    default: return "unknown";
    }
}
}
