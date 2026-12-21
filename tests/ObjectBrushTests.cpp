#include "../Vanir/ObjectBrush.h"
#include <cassert>
int main(){
    ObjectBrush::Settings settings;
    for(int seed=-100;seed<100;++seed){
        settings.seed=seed;
        settings.density=32;
        const auto all=ObjectBrush::Pattern(settings);
        assert(all.size()==32);
        settings.density=8;
        const auto subset=ObjectBrush::Pattern(settings);
        assert(subset.size()==8);
        for(size_t i=0;i<subset.size();++i){
            const auto a=all[i],b=subset[i];
            assert(a.x==b.x && a.z==b.z && a.scale==b.scale && a.yaw==b.yaw);
            assert(a.x*a.x+a.z*a.z<=4.00001f && std::abs(a.yaw)<=180);
            assert(a.scale>=settings.low && a.scale<=settings.high);
        }
        ++settings.seed;
        assert(ObjectBrush::Pattern(settings)[0].x!=all[0].x);
    }
    settings.low=2;settings.high=1;settings.yaw=0;settings.density=1000;
    const auto fixed=ObjectBrush::Pattern(settings);
    assert(fixed.size()==32 && fixed.back().yaw==0 && fixed.back().scale==2);
}
