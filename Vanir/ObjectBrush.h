#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <random>
#include <vector>

namespace ObjectBrush {
struct Settings {
    int seed=42, density=6;
    float radius=2.f, yaw=180.f, low=.65f, high=1.15f;
};
struct Sample { float x,z,yaw,scale; };

// Consume exactly four generator outputs per copy. Higher densities preserve
// the earlier placements, including across 32- and 64-bit editor builds.
inline std::vector<Sample> Pattern(const Settings& s){
    std::mt19937 engine(static_cast<std::uint32_t>(s.seed));
    auto unit=[&]{return float(engine()>>8)*(1.f/16777216.f);};
    const int count=std::clamp(s.density,1,32);
    const float low=std::clamp(s.low,.05f,5.f),high=std::clamp(s.high,low,5.f);
    std::vector<Sample> result;
    result.reserve(count);
    for(int i=0;i<count;++i){
        const float angle=6.283185307f*unit();
        const float r=std::clamp(s.radius,.05f,25.f)*std::sqrt(unit());
        const float yaw=(2*unit()-1)*std::clamp(s.yaw,0.f,180.f);
        result.push_back({r*std::cos(angle),r*std::sin(angle),yaw,low+(high-low)*unit()});
    }
    return result;
}
}
