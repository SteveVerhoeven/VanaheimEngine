#include "../Game/SignalStation.h"
#include "../VanaheimEngine/PlayerHealth.h"
#include "../VanaheimEngine/Interactions.h"
#include <cassert>
#include <iostream>

int main(){
    using namespace Physics;
    using namespace Gameplay;
    using R=Coldwatch::Role;
    District::Batch shell,lights;
    Coldwatch::Scenery(shell,lights);
    for(const auto* batch:{&shell,&lights}){
        assert(!batch->indices.empty());
        for(auto index:batch->indices)assert(index<batch->vertices.size());
        for(const auto& v:batch->vertices)assert(std::isfinite(v.n.x+v.n.y+v.n.z));
    }
    for(bool eastFirst:{false,true}){
        World w;
        PlayerHealth hp;
        hp.Enable(100);
        Interactions a;
        CharacterMotor player(1,{{0,1,0}},0,{});
        Id id=1;
        Coldwatch::Layout([&](const char* name,District::V p,District::V size,District::V,R role){
            Settings b;
            b.halfX=size.x*.5f;b.halfY=size.y*.5f;b.halfZ=size.z*.5f;
            b.trigger=role==R::Heat || role==R::Checkpoint || role==R::Arc || role==R::Exit;
            if(b.trigger){b.halfY=.25f;b.offsetY=.225f;}
            assert(w.Add(++id,b,{{p.x,p.y,p.z}}));
            if(role==R::Checkpoint)hp.Add(id,{Effect::Checkpoint});
            if(role==R::Heat)hp.Add(id,{Effect::Heal,20,.5f});
            if(role==R::Arc)hp.Add(id,{Effect::Damage,20,1.f});
            if(role==R::Gate || role==R::Panel || role==R::Exit || role==R::Fuse)
                a.Register(id,{role==R::Gate?Action::Door:role==R::Panel?Action::Button:
                    role==R::Exit?Action::Finish:Action::Pickup,3,4.4f,7},name);
        });
        a.PrepareObjective();
        assert(w.Add(1,player.Capsule(),{{0,1,0}}));
        auto step=[&](int n,float forward=0,float side=0,bool use=false){
            for(int i=0;i<n && !a.Complete();++i){
                Command cmd;cmd.forward=forward;cmd.side=side;
                const bool r=player.Drive(w,cmd);
                w.Step();player.AfterStep(w);hp.Tick(w,player,r,false);
                auto eye=w.GetPose(1).position;eye.y+=.72f;
                a.Tick(w,1,eye,{0,0,1},use);
            }
        };
        step(30);step(57,1);
        assert(hp.Checkpoint());
        float sign=eastFirst?1.f:-1.f;
        step(75,0,sign);step(51,1);step(1,0,0,true);
        assert(a.Secured()==1 && hp.Current()==(eastFirst?100:80));
        step(51,-1);step(150,0,-sign);step(51,1);step(1,0,0,true);
        assert(a.Secured()==2);
        step(51,-1);step(eastFirst?45:105,0,sign);step(189,1);
        step(1,0,0,true);
        assert(a.Objective().find("Reach")!=std::string::npos);
        step(30,0,1);step(135,1);
        assert(a.Complete() && hp.Deaths()==0);
        std::cout<<(eastFirst?"East":"West")<<" first, both fuses, gate and extraction passed. HP "<<hp.Current()<<"\n";
    }
}
