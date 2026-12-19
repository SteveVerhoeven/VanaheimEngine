#include "AssetPack.h"
#include <cassert>
#include <iostream>
#include <sstream>
#include <iterator>

static void Reject(const std::string& bytes){
    std::istringstream input(bytes);
    try{
        const AssetPack::Archive bad(input);
    }catch(const std::runtime_error&){return;}
    throw std::logic_error("Invalid pack accepted");
}

int main(int argc,char** argv){
    if(argc!=2)return 2;
    std::ifstream input(argv[1],std::ios::binary);
    const std::string raw{std::istreambuf_iterator<char>(input),{}};
    AssetPack::Mount(argv[1]);
    const auto& pack=*AssetPack::mounted;
    assert(pack.Count()==4 && pack.Bytes()==raw.size());
    assert(pack.Require("../Game/Assets/Characters/SignalKeeper.gltf").find("data:")!=std::string::npos);
    assert(pack.Require("VanaheimEngine/Resources/Fonts/Roboto/Roboto-Regular.ttf").size()>1000);
    for(const auto* name:{"ToneMap.fx","PosCol3D_MeshTest.fx"})
        assert(!pack.Require(std::string("../VanaheimEngine/Resources/Shaders/")+name).empty());
    bool missing=false;
    try{pack.Require("no-such-file");}catch(const std::runtime_error&){missing=true;}
    assert(missing);
    for(std::size_t n:{0u,8u,12u,20u,70u,4096u})Reject(raw.substr(0,n));
    Reject(raw.substr(0,raw.size()-1));
    Reject(raw+"extra");
    auto bad=raw;
    bad.back()^=1;
    Reject(bad);
    bad=raw;
    bad[0]='?';
    Reject(bad);
    bad=raw;
    bad[19]=127;
    Reject(bad);
    bad=raw;
    bad[24]='/';
    Reject(bad);
    bad=raw;
    bad[8]=8;
    bad+=raw.substr(12);
    Reject(bad);
    std::cout<<"Asset pack passed. Four assets, lookup, truncation, checksum, bounds, names, duplicates and trailing data.\n";
}
