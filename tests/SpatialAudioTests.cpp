#include "../VanaheimEngine/SpatialAudio.h"
#include "../Game/StationSounds.h"
#include <cassert>
#include <limits>
#include <iostream>

int main(){
    using namespace SpatialAudio;
    const auto at=[](Point p,float yaw=0.f){return Pan({{},yaw},{p,10,1});};
    const auto center=at({});
    const auto left=at({-2,0,0});
    const auto right=at({2,0,0});
    const auto behind=at({2,0,0},3.14159265f);
    const auto turned=at({0,0,2},1.57079633f);
    assert(center.left==center.right && center.left>0);
    assert(left.left>left.right && left.left==right.right && left.right==right.left);
    assert(behind.left>behind.right && turned.left>turned.right);
    const auto above=at({0,2,0});
    assert(above.left==above.right && above.left<center.left);
    assert(std::abs(left.left*left.left+left.right*left.right-2*above.left*above.left)<.00001f);
    assert(at({0,4,0}).right<above.right && at({0,10,0}).left==0 && at({11,0,0}).right==0);
    assert(at({std::numeric_limits<float>::quiet_NaN(),0,0}).left==0);
    assert(Pan({},{{},0,1}).left==0);
    const auto inf=std::numeric_limits<float>::infinity();
    assert(Pan({},{{1,0,0},inf,1}).right==0);
    const auto half=Mix(left,.5f,false);
    assert(half.left==left.left*.5f && half.right==left.right*.5f);
    assert(Mix(left,1,true).left==0 && Mix(left,1,true).right==0);
    assert(Mix(left,1,false).left==left.left && Mix(left,1,false).right==left.right);
    assert(Mix(left,-1,false).left==0 && Mix(left,2,false).right==left.right);
    assert(Mix(left,inf,false).right==0 && Mix(left,NAN,false).left==0);
    for(int i=0;i<StationSounds::Count;++i){
        const auto cue=static_cast<StationSounds::Cue>(i);
        const auto& pcm=StationSounds::Samples(cue);
        assert(!pcm.empty() && pcm.front()==0 && pcm.back()==0);
        double energy=0;
        for(auto sample:pcm)energy+=double(sample)*sample;
        assert(energy/pcm.size()>1000000.);
    }
    assert(StationSounds::Samples(StationSounds::WestFuse)!=StationSounds::Samples(StationSounds::EastFuse));
    std::cout<<"Spatial audio passed: yaw, distance, height, cutoff, bus level, mute, invalid input and seven PCM clips.\n";
}
