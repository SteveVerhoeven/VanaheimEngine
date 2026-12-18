#pragma once
#include "District.h"

// Coldwatch prototype 01. The level layout is shared by the editor and route tests.
namespace Coldwatch {
using District::V;
using District::Batch;
constexpr V steel{.085f,.145f,.19f},ink{.029f,.05f,.075f},rust{.46f,.125f,.05f};
constexpr V ice{.56f,.71f,.81f},gold{1.f,.43f,.045f},teal{.02f,.91f,.92f};
enum class Role { Solid, Fuse, Gate, Panel, Checkpoint, Heat, Arc, Exit };

template<class Place> void Layout(Place put){
    using R=Role;
    put("Platform 07",{0,-.25f,12},{18,.5f,32},ice,R::Solid);
    put("South fence",{0,1,-3.85f},{18,2,.3f},steel,R::Solid);
    put("Buffer stop",{0,1,27.85f},{18,2,.3f},steel,R::Solid);
    put("Blue line",{0,.025f,3},{17.6f,.05f,1},{.06f,.38f,1},R::Checkpoint);
    for(float side:{-1.f,1.f}){
        const bool west=side<0;
        const float x=5*side;
        put(west?"West fence":"East fence",{side*8.85f,1,12},{.3f,2,32},steel,R::Solid);
        put(west?"West substation":"East substation",{x,1.8f,12},{5,3.6f,3.6f},rust,R::Solid);
        put(west?"West socket":"East socket",{x,.63f,9.5f},{.9f,1.26f,.92f},ink,R::Solid);
        put(west?"West fuse":"East fuse",{x,1.6f,9.5f},{.52f,.68f,.44f},teal,R::Fuse);
        put(west?"West shutter":"East shutter",{side*5.25f,2,19},{7.5f,4,.65f},steel,R::Solid);
        put(west?"West signal":"East signal",{side*2,2,25},{.24f,4,.24f},gold,R::Solid);
    }
    put("Insulated divider",{0,.76f,8.75f},{2,1.52f,4.5f},steel,R::Solid);
    put("Faulted cable",{-5,.025f,5.6f},{5.4f,.05f,1.2f},{1,.045f,.018f},R::Arc);
    put("Heater",{5,.025f,7.2f},{3,.05f,1.5f},{.08f,.96f,.32f},R::Heat);
    put("North checkpoint",{0,.025f,13.8f},{4.8f,.05f,1},{.06f,.38f,1},R::Checkpoint);
    put("Signal desk",{-2,1.6f,18.48f},{.76f,.72f,.32f},gold,R::Panel);
    put("Track gate",{0,1.98f,19},{2.96f,3.96f,.56f},rust,R::Gate);
    put("Evacuation platform",{0,.025f,25},{3.74f,.05f,2},teal,R::Exit);
}

// Non-colliding details are batched by finish. All walkable surfaces and
// barriers are defined in Layout, including the snow-covered platform.
inline void Scenery(Batch& shell,Batch& lamps){
    shell.box(0,-.85f,12,120,.5f,120,ice);
    for(float side:{-1.f,1.f}){
        const float x=side*5;
        shell.box(x,3.71f,12,5.5f,.22f,4.1f,ice);
        shell.box(x,3.41f,9.8f,5.5f,.28f,1.4f,ink);
        for(int k=-2;k<=2;++k){
            const float dx=x+float(k)*1.01f;
            shell.box(dx,2.7f,10.18f,.98f,.92f,.1f,ink);
            lamps.box(dx,2.7f,10.11f,.88f,.72f,.03f,{1.f,.43f,.12f});
            shell.box(dx,2.7f,10.08f,.04f,.78f,.04f,ink);
            shell.box(dx,.85f,10.14f,.055f,1.7f,.13f,steel);
        }
        shell.box(x,.12f,9.5f,1.08f,.24f,1.04f,ink);
        lamps.box(x,1.24f,9.5f,.98f,.07f,.97f,teal);
        // Framed hazard and heater lanes, with a second route around each.
        const V hue=side<0?V{1,.05f,.016f}:V{.07f,.8f,.28f};
        for(float edge:{-1.f,1.f}){
            const float post=x+edge*2.35f;
            shell.box(post,1.7f,10.06f,.2f,3.4f,.22f,steel);
            lamps.box(post,1.7f,9.92f,.1f,2.95f,.045f,hue);
            for(int j=0;j<5;++j)
                shell.box(x+edge*1.1f,.009f,1.6f*float(j),.13f,.017f,1.06f,steel);
        }
        for(int j=0;j<8;++j){
            const float z=-2+float(j)*4;
            shell.box(side*8.8f,1.08f,z,.3f,2.16f,.3f,ink);
            lamps.box(side*8.8f,2.19f,z,.21f,.1f,.21f,gold);
        }
        shell.box(side*8.85f,2.02f,12,.34f,.06f,32,ice);
        shell.box(side*5.25f,4.05f,19,7.5f,.12f,.8f,ice);
        for(int j=0;j<10;++j)
            shell.box(side*(1.64f+.78f*float(j)),2,18.644f,.08f,4,.1f,ink);
        lamps.box(side*1.56f,2,18.55f,.08f,3.86f,.1f,gold);
        // Bunkers and distant firs.
        for(int j=0;j<13;++j){
            const float z=-12+5*float(j),h=6+float((j*7)%5);
            const float u=side*(15+float((j*17)%9));
            shell.tube(u,z,-1,2,.3f,.23f,ink);
            for(int k=0;k<3;++k){
                const float f=float(k);
                shell.tube(u,z,1+f*1.7f,h+f,2.45f-f*.42f,.03f,steel);
                shell.tube(u,z,1.5f+f*1.7f,h+f+.16f,2.32f-f*.42f,.03f,ice);
            }
        }
        for(int i=0;i<5;++i){
            const float z=-6.f+float(i)*12.f;
            shell.tube(side*42,z,-4,17+float(i%3)*5,19,.3f,{.25f,.37f,.46f});
        }
        // Trestle carrying the station beacon.
        for(int j=0;j<5;++j){
            const float y=4.f*float(j);
            shell.box(side*1.8f,y+2,32,.25f,4,.25f,steel);
            shell.beam({side*1.8f,y,32},{-side*1.8f,y+4,32},.14f,steel);
        }
        for(int j=0;j<6;++j){
            const float z=1.5f+float(j)*3;
            shell.box(side*.86f,.012f,z,.095f,.023f,3,steel);
            shell.box(0,.01f,z,2.36f,.019f,.23f,ink);
        }
    }
    shell.box(0,4.55f,19,5.4f,1.2f,1.2f,ink);
    shell.box(0,5.21f,19,5.6f,.14f,1.3f,ice);
    // Station number 07 in illuminated geometric lettering.
    for(float y:{4.18f,4.92f})lamps.box(-.43f,y,18.36f,.52f,.1f,.08f,gold);
    for(float x:{-.68f,-.18f})lamps.box(x,4.55f,18.36f,.1f,.8f,.08f,gold);
    lamps.box(.46f,4.92f,18.36f,.66f,.1f,.08f,gold);
    lamps.beam({.76f,4.92f,18.36f},{.35f,4.15f,18.36f},.1f,gold);
    shell.box(0,20,32,5,.36f,4,steel);
    shell.box(0,21,32,3.8f,2,3.6f,rust);
    lamps.box(0,21.2f,30.18f,3.55f,.75f,.08f,gold);
    shell.box(0,22.1f,32,4.6f,.24f,4.4f,ice);
    shell.tube(0,32,22,26,.11f,.11f,steel);
    lamps.box(0,26,32,.37f,.48f,.37f,{1,.025f,.01f});
    for(int i=-3;i<=3;++i)
        shell.tube(float(i)*14,57,-6,16+float((i+4)%3)*4,21,.3f,ice);
}
}
