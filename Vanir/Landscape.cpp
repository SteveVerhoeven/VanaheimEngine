#include "VanirPCH.h"
#include "Landscape.h"
#include "StaticAsset.h"
#include "Scene.h"
#include "Mesh.h"
#include "Material_Basic.h"
#include "Vanir.h"
#include "EditorHistory.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <random>
#include <array>

namespace Landscape
{
using namespace DirectX;
using Assets::Part;
constexpr int Side=33;
static const XMFLOAT3 palette[]={{.64f,.74f,.85f},{.16f,.14f,.12f},{.035f,.09f,.055f},{.22f,.24f,.27f}};
// Three explicit blend weights, with rock filling the remainder.
static const XMFLOAT3 weights[]={{1,0,0},{0,1,0},{0,0,1},{0,0,0}};
static void Rebuild(Part& p)
{
    p.grid=true;
    p.weathering=.8f;
    p.roughness=.91f;
    auto h=[&](int x,int z)
    {
        return p.vertices[std::clamp(x,0,32)+Side*std::clamp(z,0,32)].Position.y;
    };
    for(int z=0;z<Side;++z)
    for(int x=0;x<Side;++x)
    {
        auto i=static_cast<uint32_t>(x+z*Side);
        auto n=XMVectorSet(h(x-1,z)-h(x+1,z),2,h(x,z-1)-h(x,z+1),0);
        XMStoreFloat3(&p.vertices[i].Normal,XMVector3Normalize(n));
        if(x<32 && z<32) p.indices.insert(p.indices.end(),{i,i+33,i+1,i+1,i+33,i+34});
    }
}
static Part Tile(XMFLOAT3 origin,float amplitude,int seed)
{
    Part p;
    p.name="Terrain "+std::to_string(int(origin.x))+" / "+std::to_string(int(origin.z));
    for(int z=-16;z<=16;++z)
    for(int x=-16;x<=16;++x)
    {
        float a=origin.x+float(x), b=origin.z+float(z), phase=float(seed)*.37f;
        float y=amplitude*(.55f+.32f*std::sin(.18f*a+phase)*std::cos(.22f*b)+.13f*std::sin(.58f*b+.31f*a));
        Vertex_Input v{};
        v.Position={float(x),y,float(z)};
        v.UV={a*.25f,b*.25f};
        v.Color=weights[y<.37f*amplitude?3:0];
        p.vertices.push_back(v);
    }
    Rebuild(p);
    return p;
}
static bool Brush(GameObject& obj,float x,float z,float radius,float height,int paint)
{
    auto* model=obj.GetComponent<ModelComponent>();
    auto* mesh=model?model->GetMesh():nullptr;
    if(!mesh || mesh->terrainGrid.size()!=Side*Side) return false;
    Part p;
    p.vertices=mesh->terrainGrid;
    for(auto& v:p.vertices)
    {
        float a=v.Position.x-x,b=v.Position.z-z;
        float w=std::clamp(1-(a*a+b*b)/(radius*radius),0.f,1.f);
        w=w*w*(3-2*w);
        v.Position.y+=w*height;
        if(paint>=0) XMStoreFloat3(&v.Color,XMVectorLerp(XMLoadFloat3(&v.Color),XMLoadFloat3(&weights[paint]),w));
    }
    Rebuild(p);
    return Assets::Replace(obj,p);
}
static Part Grove(int seed,int count,const std::vector<Vertex_Input>* grid)
{
    Part p;
    p.name="Pine stand";
    p.roughness=.93f;
    p.weathering=.55f;
    auto cone=[&](float y,float h,float r,XMFLOAT3 color,int sides)
    {
        for(int i=0;i<sides;++i)
        {
            float a=XM_2PI*float(i)/float(sides),b=XM_2PI*float(i+1)/float(sides);
            XMFLOAT3 l{r*std::cos(a),y,r*std::sin(a)},tip{0,y+h,0},right{r*std::cos(b),y,r*std::sin(b)};
            auto n=XMVector3Normalize(XMVector3Cross(XMLoadFloat3(&tip)-XMLoadFloat3(&l),XMLoadFloat3(&right)-XMLoadFloat3(&l)));
            for(auto point:{l,tip,right})
            {
                Vertex_Input v{};
                v.Position=point; v.Color=color;
                XMStoreFloat3(&v.Normal,n);
                p.indices.push_back(static_cast<uint32_t>(p.vertices.size()));
                p.vertices.push_back(v);
            }
        }
    };
    cone(-.3f,3,.18f,{.08f,.053f,.036f},7);
    cone(.7f,4.7f,1.14f,palette[2],9);
    p.coarseIndices=static_cast<unsigned>(p.indices.size());
    for(int i=0;i<5;++i)
    {
        float level=float(i);
        cone(.7f+level*.84f,1.85f,1.45f-.2f*level,{.022f,.062f,.047f},10);
        cone(.93f+level*.84f,1.68f,1.31f-.19f*level,{.44f,.53f,.57f},10);
    }
    std::mt19937 rng(static_cast<unsigned>(seed));
    std::uniform_real_distribution<float> unit(0,1);
    for(int i=0;i<count;++i)
    {
        float x=unit(rng)*30-15,z=unit(rng)*30-15;
        float y=grid?grid->at(int(x+16.5f)+33*int(z+16.5f)).Position.y:0;
        p.scatter.emplace_back(x,y,z,.6f+unit(rng)*1.15f);
    }
    return p;
}
static Part Plane(bool water,float width,float depth,int paint)
{
    Part p;
    p.name=water?"Water":"Ground mark";
    p.metal=water?.32f:0;
    p.roughness=water?.085f:.9f;
    p.water=water;
    for(int i=0;i<4;++i)
    {
        Vertex_Input v{};
        v.Position={(i>=2?.5f:-.5f)*width,0,(i==1 || i==2?.5f:-.5f)*depth};
        v.Color=water?XMFLOAT3{.018f,.068f,.105f}:palette[paint];
        p.vertices.push_back(v);
    }
    p.indices={0,1,2,0,2,3};
    return p;
}
// A 3x3 rolling window. Positive modulo maps each world cell to one
// reusable slot and only the incoming strip changes when crossing an edge.
struct Cell
{
    GameObject* object=nullptr;
    std::weak_ptr<int> life;
    int x=0,z=0;
};
struct WindowState
{
    std::array<Cell,9> cells{};
    std::weak_ptr<int> scene;
    int seed=0;
    float level=0, amplitude=0;
    bool running=false;

    bool Fill(Scene& target,int cx,int cz)
    {
        for(int z=cz-1;z<=cz+1;++z)
        for(int x=cx-1;x<=cx+1;++x)
        {
            auto& cell=cells[(x%3+3)%3+3*((z%3+3)%3)];
            if(!cell.life.expired() && cell.x==x && cell.z==z) continue;
            XMFLOAT3 origin{float(x)*32,level,float(z)*32};
            auto part=Tile(origin,amplitude,seed);
            if(cell.life.expired())
            {
                cell.object=Assets::Place(target,part,origin);
                if(!cell.object) return false;
                cell.life=cell.object->Lifetime();
            }
            else
            {
                if(!Assets::Replace(*cell.object,part)) return false;
                cell.object->GetComponent<TransformComponent>()->Translate(origin);
                cell.object->GetComponent<NameComponent>()->SetName(part.name);
            }
            cell.x=x; cell.z=z;
            break; // At most one upload per row per frame.
        }
        return true;
    }
};
static WindowState stream;
void Tick(Scene& scene)
{
    if(!stream.running) return;
    if(stream.scene.lock()!=scene.Contents().lock()) { stream=WindowState{}; return; }
    const auto eye=scene.GetSceneCamera()->GetComponent<TransformComponent>()->GetPosition();
    if(std::abs(eye.x)>1.e6f || std::abs(eye.z)>1.e6f) return;
    stream.running=stream.Fill(scene,int(std::round(eye.x/32)),int(std::round(eye.z/32)));
}
void Draw(Scene& scene)
{
    static int cell[2]={0,1},seed=23,count=28,paint=1;
    static float amplitude=2,level=0,xz[2]{},radius=5,step=.5f,span[2]={8,6};
    static std::string status;
    auto* inspector=Locator::GetEditorService()->GetUI<InspectorUI>();
    auto* selected=inspector->GetHighlightedCameraGameobject();
    auto* model=selected?selected->GetComponent<ModelComponent>():nullptr;
    auto* mesh=model?model->GetMesh():nullptr;
    bool grid=mesh && mesh->terrainGrid.size()==Side*Side;
    ImGui::SliderInt2("Cell X / Z",cell,-32,32);
    ImGui::DragFloat("Elevation",&level,.1f);
    ImGui::SliderFloat("Relief",&amplitude,0,12);
    ImGui::SliderInt("Seed",&seed,1,999);
    XMFLOAT3 center{float(cell[0])*32,level,float(cell[1])*32};
    auto place=[&](Part p,XMFLOAT3 at)
    {
        auto* added=Assets::Place(scene,p,at);
        if(added) inspector->SetHighlightedGameObject(added);
        status=added?p.name+" added":"Could not upload mesh";
    };
    if(ImGui::Button("Frame cell"))
    {
        auto* camera=scene.GetSceneCamera()->GetComponent<TransformComponent>();
        camera->Translate(center.x,center.y+amplitude+9,center.z-24);
        camera->Rotate(23,0,0);
    }
    if(ImGui::Button("Add winter bank"))
    {
        auto patch=Tile(center,amplitude,seed);
        auto trees=Grove(seed,std::clamp(count,1,64),&patch.vertices);
        place(std::move(patch),center);
        place(std::move(trees),center);
    }
    if(!stream.running && ImGui::Button("Stream 3 x 3"))
    {
        stream=WindowState{};
        stream.scene=scene.Contents();
        stream.amplitude=amplitude; stream.level=level; stream.seed=seed;
        stream.running=true;
    }
    if(stream.running)
    {
        ImGui::TextWrapped("Moving cells regenerate. Freeze before editing. Saving stores the current tiles.");
        if(ImGui::Button("Freeze tiles")) stream.running=false;
    }
    if(ImGui::Button("Add 32 m tile")) place(Tile(center,amplitude,seed),center);
    ImGui::Combo("Paint",&paint,"Snow\0Soil\0Needles\0Stone\0");
    if(grid && !stream.running)
    {
        ImGui::SliderFloat2("Brush X / Z",xz,-16,16);
        ImGui::SliderFloat("Radius",&radius,1,16);
        ImGui::SliderFloat("Step",&step,.05f,3);
        auto apply=[&](float delta,int color)
        {
            const bool applied=Brush(*selected,xz[0],xz[1],radius,delta,color);
            status=applied?"Tile updated":"Brush failed";
            if(applied)Locator::GetEditorService()->GetUI<InspectorUI>()->History().MarkExternal();
        };
        if(ImGui::Button("Raise")) apply(step,-1);
        ImGui::SameLine();
        if(ImGui::Button("Lower")) apply(-step,-1);
        ImGui::SameLine();
        if(ImGui::Button("Paint")) apply(0,paint);
    }
    else ImGui::TextWrapped("Select a terrain tile to sculpt and paint.");
    ImGui::SliderInt("Pines",&count,1,64);
    if(!stream.running && ImGui::Button("Plant grove"))
    {
        auto at=grid?selected->GetComponent<TransformComponent>()->GetPosition():center;
        place(Grove(seed,std::clamp(count,1,64),grid?&mesh->terrainGrid:nullptr),at);
    }
    ImGui::SliderFloat2("Size",span,.1f,32);
    if(ImGui::Button("Water")) place(Plane(true,span[0],span[1],0),center);
    ImGui::SameLine();
    if(ImGui::Button("Mark")) place(Plane(false,span[0],span[1],std::clamp(paint,0,3)),{center.x,level+.012f,center.z});
    ImGui::TextWrapped("%s",status.c_str());
}
void Smoke(Scene& scene)
{
    // Exercise slot reuse away from the render camera, with no extra scene draws afterwards.
    WindowState test;
    test.amplitude=1;
    const size_t initial=scene.GetObjects().size();
    bool recycled=true;
    for(int i=0;i<3;++i) recycled=test.Fill(scene,-2,-6) && recycled;
    recycled=test.Fill(scene,-1,-6) && recycled && scene.GetObjects().size()==initial+9;
    for(auto& cell:test.cells)
    {
        if(cell.life.expired() || cell.x < -2 || cell.x > 0) recycled=false;
        if(!cell.life.expired()) scene.RemoveGameObject(cell.object);
    }
    XMFLOAT3 origin{0,-.3f,64};
    auto tile=Tile(origin,6,23);
    auto* ground=Assets::Place(scene,tile,origin);
    bool ok=recycled && ground && Brush(*ground,0,0,5,.5f,1);
    if(ok)
    {
        auto* mesh=ground->GetComponent<ModelComponent>()->GetMesh();
        ok=mesh->terrainGrid.at(544).Color.y==1.f && mesh->terrainGrid.at(544).Position.y==tile.vertices.at(544).Position.y+.5f &&
            Assets::Place(scene,Grove(17,32,&mesh->terrainGrid),origin) &&
            Assets::Place(scene,Plane(true,3,2,0),{3,.02f,-9}) &&
            Assets::Place(scene,Plane(false,1,1,1),{0,.03f,-50});
    }
    std::ofstream(ok?"smoke-world.txt":"smoke-errors.txt",std::ios::app)<<"Rolling cells, terrain, brush, grove, water: "<<ok<<std::endl;
}
}
