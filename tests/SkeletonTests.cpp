#define CGLTF_IMPLEMENTATION
#include "../Libs/cgltf/cgltf.h"
#undef CGLTF_IMPLEMENTATION
#include "../VanaheimEngine/GltfSkin.h"
#include <iostream>

int main()
{
    using namespace Skeletal;
    cgltf_options opt{};
    cgltf_data* raw=nullptr;
    const char* path="Game/Assets/Characters/SignalKeeper.gltf";
    Check(cgltf_parse_file(&opt,path,&raw)==cgltf_result_success,"Open Signal Keeper");
    std::unique_ptr<cgltf_data,decltype(&cgltf_free)> owned(raw,cgltf_free);
    Check(cgltf_load_buffers(&opt,raw,path)==cgltf_result_success &&
        cgltf_validate(raw)==cgltf_result_success,"Validate glTF");
    const auto& prim=raw->meshes[0].primitives[0];
    const auto* positions=cgltf_find_accessor(&prim,cgltf_attribute_type_position,0);
    const auto* normals=cgltf_find_accessor(&prim,cgltf_attribute_type_normal,0);
    auto rig=DecodeSkin(*raw,raw->skins[0],prim,positions->count);
    Check(rig->bones.size()==15 && rig->clips.size()==2 && rig->clips[0].duration==3,"Missing wave");
    Palette a,b,c;
    Check(a.Evaluate(*rig,0,0) && b.Evaluate(*rig,0,.75f) && c.Evaluate(*rig,0,3),"Evaluate pose");
    float travel=0;
    for(size_t i=0;i<positions->count;++i){
        Vec p{0,0,0,1},n{},x,y,z,normal;
        Check(cgltf_accessor_read_float(positions,i,p.data(),3) &&
            cgltf_accessor_read_float(normals,i,n.data(),3),"Input vectors");
        a.Deform(rig->influences[i],p,n,x,normal);
        b.Deform(rig->influences[i],p,n,y,normal);
        Check(Finite(y) && std::abs(Dot(normal,normal)-1)<1.e-4f,"Position or normal");
        c.Deform(rig->influences[i],p,n,z,normal);
        for(int j=0;j<3;++j){
            Check(std::abs(x[j]-z[j])<1.e-4f,"Loop seam");
            travel=(std::max)(travel,std::abs(x[j]-y[j]));
        }
    }
    Check(travel>.15f,"Wave should move");
    Playback playback;
    Check(Advance(2.75f,.5f,rig->clips[0],playback)==.25f,"Wrap");
    playback.loop=false;
    Check(Advance(2.75f,.5f,rig->clips[0],playback)==3,"Hold final pose");
    Playback config{1,1,0,true,0,6,.5f,.25f};
    Controller ctrl;
    Check(Valid(*rig,config) && !ctrl.InRange(config,6.1f),"Enter distance");
    Check(ctrl.Tick(*rig,config,.25f,true) && ctrl.entered && ctrl.Weight()==.5f,"Half blend");
    Check(ctrl.InRange(config,6.5f) && !ctrl.InRange(config,6.8f),"Exit threshold");
    Check(!ctrl.Tick(*rig,config,0,false) && ctrl.Weight()==.5f,"Frozen transition");
    ctrl.Tick(*rig,config,.125f,false);
    Check(ctrl.exited && ctrl.phase==.25f,"Interrupt");
    ctrl.Tick(*rig,config,.125f,true);
    Check(ctrl.entered && ctrl.phase==.5f && ctrl.time==.5f,"Resume without restarting");
    ctrl.Tick(*rig,config,.25f,true);
    Check(ctrl.marked && ctrl.Weight()==1.f,"Marker crossing");
    ctrl.Tick(*rig,config,.25f,true);
    Check(!ctrl.marked && !ctrl.entered,"Repeated event");
    ctrl.Tick(*rig,config,2.75f,true);
    Check(ctrl.marked && ctrl.time==.75f,"Wrapped marker");
    ctrl.Tick(*rig,config,.5f,false);
    Check(ctrl.time==0 && ctrl.Weight()==0,"Reset response clock");
    config.loop=false;config.fade=0;config.marker=1;
    ctrl.Tick(*rig,config,4,true);
    Check(ctrl.marked && ctrl.Weight()==1 && ctrl.time==3,"One shot");
    ctrl.Tick(*rig,config,1,true);
    Check(!ctrl.marked && ctrl.time==3,"End marker repeated");
    config.response=1;
    Check(!Valid(*rig,config),"Duplicate states");
    config.response=99;
    Check(!Valid(*rig,config),"Invalid response");
    config.response=0;config.fade=-.1f;
    Check(!Valid(*rig,config),"Negative fade");
    Check(a.Evaluate(*rig,1,1) && b.Evaluate(*rig,0,1) && c.Evaluate(*rig,1,1,0,1,.5f),"Two clip palette");
    const auto& q=c.poses[12].q;
    Check(std::abs(Dot(q,q)-1)<1.e-5f && std::abs(Dot(q,a.poses[12].q))<.999f &&
        std::abs(Dot(q,b.poses[12].q))<.999f,"Expected an intermediate unit quaternion");
    Check(!c.Evaluate(*rig,1,1,5,0,.4f),"Out-of-bounds blend");
    std::cout<<"Controller transition, interruption, hysteresis, marker, one-shot and joint blend passed.\n";
    Track channel{0,Translation,true,{{0,{0,0,0,0}},{1,{1,0,0,0}}}};
    Check(Sample(channel,.5f)[0]==0,"STEP");
    channel.step=false;
    Check(Sample(channel,.5f)[0]==.5f,"LINEAR");
    channel.path=Rotation;
    channel.keys[0].value={0,0,0,-1};
    channel.keys[1].value={0,0,0,1};
    Check(Sample(channel,.5f)[3]==-1,"Shortest arc");
    Rig pair;
    pair.bones.resize(2);
    pair.bones[0].rest.t={1,0,0,0};
    pair.bones[1].parent=0;
    pair.bones[1].rest.t={0,2,0,0};
    pair.bones[1].inverseBind.row[1][3]=-1;
    pair.influences.push_back({{0,1,0,0},{.25f,.75f,0,0}});
    Validate(pair,1);
    Check(a.Evaluate(pair,0,0),"Static bind");
    Vec pos,normal;
    a.Deform(pair.influences.front(),{1,1,1,1},{0,1,0,0},pos,normal);
    Check(pos[0]==2 && pos[1]==1.75f,"Hierarchy, inverse bind or weighted blend");
    auto reject=[&](auto change){
        auto invalid=*rig;
        change(invalid);
        try{Validate(invalid,positions->count);}catch(const std::runtime_error&){return;}
        throw std::runtime_error("Invalid skin accepted");
    };
    reject([](Rig& r){r.bones.front().parent=0;});
    reject([](Rig& r){r.influences.front().joint[0]=255;});
    reject([](Rig& r){r.influences.front().weight={};});
    reject([](Rig& r){r.clips[0].tracks[0].keys[1].time=0;});
    reject([](Rig& r){r.clips[0].tracks[0].keys[0].value={};});
    std::cout<<"Signal Keeper "<<positions->count<<" vertices, 15 joints, max displacement along one axis "
             <<travel<<" m. Loop, interpolation, weighted pose and rejections passed.\n";
}
