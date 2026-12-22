#include "../VanaheimEngine/Dx11Provenance.h"
#include <cassert>
#include <initializer_list>

using namespace Dx11Provenance;

int main()
{
    // Synthetic combinations. These exercise classification, not actual GPU hardware.
    for (const auto request : {Request::Hardware, Request::Warp}) {
        assert(Classify(false, request, AdapterFlag::Unknown) == Classification::Unknown);
        assert(Classify(false, request, AdapterFlag::Software) == Classification::Unknown);
        assert(Classify(false, request, AdapterFlag::NonSoftware) == Classification::Unknown);
        assert(Classify(true, request, AdapterFlag::Unknown) == Classification::Unknown);
        assert(Classify(true, request, AdapterFlag::Software) == Classification::Software);
    }
    assert(Classify(true, Request::Warp, AdapterFlag::NonSoftware) == Classification::Unknown);
    assert(Classify(true, Request::Hardware, AdapterFlag::NonSoftware) == Classification::Hardware);
}
