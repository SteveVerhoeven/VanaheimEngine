#include "../VanaheimEngine/NavigationMesh.h"
#include "../Game/SignalStation.h"
#include <cassert>
#include <iostream>

using namespace Navigation;
static void Check(const Mesh& mesh,const Path& route,Point from,Point to){
    assert(route.size()>=2 && Distance(route.front(),from)==0 && Distance(route.back(),to)==0);
    for(size_t i=1;i<route.size();++i)assert(mesh.Clear(route[i-1],route[i]));
}
int main(){
    const Rect floor{0,0,10,10};
    Mesh nav;
    assert(nav.Build(floor,{},.35f));
    assert(nav.Count()==1 && !nav.Walkable({.3f,4}));
    assert(nav.Find({1,1},{9,9}).size()==2);
    assert(nav.Find({1,1},{1,1}).size()==2);
    assert(nav.Find({-2,1},{1,1}).empty());
    assert(nav.Find({1,1},{NAN,1}).empty());
    assert(nav.Build(floor,{{4,0,6,6},{4,3,5,7}},.35f));
    assert(!nav.Walkable({3.7f,5}) && nav.Find({1,1},{5,5}).empty());
    assert(nav.Blocked().size()==2 && std::abs(nav.Blocked()[0].x0-3.65f)<.0001f);
    assert(!nav.Walkable(nav.Blocked()[0].Center()) && nav.Bounds().x0==.35f);
    const auto detour=nav.Find({1,1},{9,1});
    Check(nav,detour,{1,1},{9,1});
    assert(detour.size()>2 && Length(detour)>8.f);
    // A 10 cm bend alongside the wall must remain until the next leg is clear.
    assert(nav.Build(floor,{{3,1,6,6}},.35f));
    Path bend{{2.5f,6.1f},{2.5f,6.45f},{9.f,6.45f}};
    assert(nav.AdvanceRoute(bend,{2.5f,6.30f}) && bend.size()==3);
    assert(!nav.Clear(bend.front(),bend.back()));
    assert(nav.AdvanceRoute(bend,{2.5f,6.40f}) && bend.size()==2);
    Check(nav,bend,{2.5f,6.40f},{9.f,6.45f});
    assert(!nav.AdvanceRoute(bend,{2.5f,6.1f}) && bend.front().z==6.40f);
    assert(!nav.AdvanceRoute(bend,{NAN,0}));
    Path invalid;
    assert(!nav.AdvanceRoute(invalid,{1,1}));
    invalid.push_back({1,1});
    assert(!nav.AdvanceRoute(invalid,{1,1}));
    assert(std::abs(TurnDegrees({0,0},{.1f,0},0)-90.f)<.001f);
    assert(std::abs(TurnDegrees({0,0},{0,1},1.57079633f)+90.f)<.001f);
    assert(std::abs(std::abs(TurnDegrees({0,0},{0,-1},0))-180.f)<.001f);
    assert(TurnDegrees({1,1},{1,1},2.f)==0);
    // Opposite corners touching do not create a portal.
    assert(nav.Build(floor,{{0,5,5,10},{5,0,10,5}},0));
    assert(!nav.Clear({1,1},{9,9}) && nav.Find({1,1},{9,9}).empty());
    const std::vector<Rect> gap{{0,4,4.7f,6},{5.3f,4,10,6}};
    assert(nav.Build(floor,gap,.35f) && nav.Find({5,1},{5,9}).empty());
    assert(nav.Build(floor,gap,.25f) && nav.Find({5,1},{5,9}).size()==2);
    assert(!nav.Build(floor,{floor},.2f) && nav.Find({1,1},{9,9}).empty());
    assert(!nav.Build(floor,{},-1) && !nav.Build({0,0,0,4},{},0));
    assert(!nav.Build(floor,{{0,0,1,NAN}},.1f));
    assert(!nav.Build(floor,std::vector<Rect>(513,floor),0));

    Rect deck,gate;
    std::vector<Rect> solid;
    Coldwatch::Layout([&](const char* name,District::V p,District::V size,District::V,Coldwatch::Role role){
        const Rect box{p.x-size.x*.5f,p.z-size.z*.5f,p.x+size.x*.5f,p.z+size.z*.5f};
        using R=Coldwatch::Role;
        if(std::string(name)=="Platform 07")deck=box;
        else if(role==R::Gate)gate=box;
        else if(role==R::Solid || role==R::Panel || role==R::Fuse || role==R::Arc)solid.push_back(box);
    });
    const Point spawn{0,0},west{-5,7.85f},east{5,7.85f},desk{-2,16.83f},exit{0,25};
    solid.push_back(gate);
    assert(nav.Build(deck,solid,.39f));
    assert(nav.Find(spawn,exit).empty());
    assert(!nav.Clear(spawn,west) && !nav.Clear(west,east) && !nav.Clear(east,desk));
    Check(nav,nav.Find(spawn,west),spawn,west);
    Check(nav,nav.Find(west,east),west,east);
    Check(nav,nav.Find(east,desk),east,desk);
    solid.pop_back();
    assert(nav.Build(deck,solid,.39f));
    Check(nav,nav.Find(desk,exit),desk,exit);
    // Verify every cell is reachable on the open station deck.
    for(size_t i=0;i<nav.Count();++i){
        const auto p=nav.Area(i).Center();
        Check(nav,nav.Find(spawn,p),spawn,p);
    }
    std::cout<<"Station passed. "<<nav.Count()<<" cells, approaches, hazard detour and gate change.\n";
}
