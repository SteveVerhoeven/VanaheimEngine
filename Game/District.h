#pragma once
#include <vector>
#include <string>
#include <cmath>
#include <cstdint>

// All dimensions are metres, Y up. Geometry stays independent of the GPU.
namespace District
{
    struct V { float x,y,z; };
    inline V operator+(V a,V b) { return {a.x+b.x,a.y+b.y,a.z+b.z}; }
    inline V operator-(V a,V b) { return {a.x-b.x,a.y-b.y,a.z-b.z}; }
    inline V operator*(V a,float k) { return {a.x*k,a.y*k,a.z*k}; }
    inline V cross(V a,V b) { return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x}; }
    inline V unit(V a) { return a*(1.f/std::sqrt(a.x*a.x+a.y*a.y+a.z*a.z)); }
    struct Vertex { V p,n,color; float u,v; };
    struct Batch
    {
        std::vector<Vertex> vertices;
        std::vector<uint32_t> indices;
        void quad(V a,V b,V c,V d,V tint)
        {
            V n=unit(cross(b-a,c-a));
            const auto idx=static_cast<uint32_t>(vertices.size());
            vertices.insert(vertices.end(),{{a,n,tint,0,1},{b,n,tint,0,0},{c,n,tint,1,0},{d,n,tint,1,1}});
            indices.insert(indices.end(),{idx,idx+1,idx+2,idx,idx+2,idx+3});
        }
        void solid(V p,V x,V y,V z,V tint)
        {
            V a=p-(x+y+z)*.5f;
            quad(a,a+y,a+y+x,a+x,tint);
            quad(a+z,a+z+x,a+z+x+y,a+z+y,tint);
            quad(a,a+z,a+z+y,a+y,tint);
            quad(a+x,a+x+y,a+x+y+z,a+x+z,tint);
            quad(a+y,a+y+z,a+y+z+x,a+y+x,tint);
            quad(a,a+x,a+x+z,a+z,tint);
        }
        void box(float x,float y,float z,float w,float h,float depth,V tint)
        {
            solid({x,y,z},{w,0,0},{0,h,0},{0,0,depth},tint);
        }
        void beam(V a,V b,float w,V tint)
        {
            V y=b-a;
            V x=unit(cross(y,std::abs(unit(y).z)>.95f ? V{1,0,0}:V{0,0,1}))*w;
            solid((a+b)*.5f,x,y,unit(cross(x,y))*w,tint);
        }
        void tube(float x,float z,float low,float high,float r,float top,V tint)
        {
            for(int i=0;i<20;++i)
            {
                const float a=static_cast<float>(i)*.31415927f,b=a+.31415927f;
                quad({x+r*std::cos(a),low,z+r*std::sin(a)},
                     {x+top*std::cos(a),high,z+top*std::sin(a)},
                     {x+top*std::cos(b),high,z+top*std::sin(b)},
                     {x+r*std::cos(b),low,z+r*std::sin(b)},tint);
            }
        }
    };
    constexpr V snow{.68f,.78f,.88f}, iron{.036f,.052f,.066f}, brick{.22f,.093f,.055f};
    constexpr V glass{.038f,.075f,.096f}, amber{3.4f,1.22f,.32f}, cement{.22f,.232f,.225f};
    // Shared local-space geometry for the visible slab and its physics body.
    constexpr V slabCenter{0,-.26f,32},slabSize{280,.5f,260};
    struct Yard
    {
        Batch yard, ground;
        struct Item { std::string name; V pivot; Batch mesh; };
        std::vector<Item> items;
        Batch& item(const char* label,V pivot)
        {
            items.push_back({std::string(label)+" "+std::to_string(items.size()+1),pivot,{}});
            return items.back().mesh;
        }
        void mill(float x,float z,int bays,int floors,V finish)
        {
            auto& building=item("Mill",{x,0,z+6});
            const float width=3.25f*static_cast<float>(bays),height=4.f*static_cast<float>(floors)+1;
            building.box(x,height*.5f,z+6,width,height,12,finish);
            building.box(x,.65f,z, width+.24f,1.32f,.32f,cement);
            building.box(x,height,z+6,width+.6f,.38f,12.6f,iron);
            building.box(x,height+.25f,z+6,width+.55f,.15f,12.5f,snow);
            for (int i=0;i<=bays;++i)
            {
                const float u=x-width*.5f+3.25f*static_cast<float>(i);
                building.box(u,height*.5f,z-.12f,.31f,height,.42f,finish*.72f);
                if (i==bays) break;
                for (int f=0;f<floors;++f)
                {
                    float y=2.72f+4*static_cast<float>(f);
                    building.box(u+1.625f,y,z-.06f,2.52f,2.42f,.18f,iron);
                    building.box(u+1.625f,y-1.21f,z-.18f,2.68f,.12f,.35f,snow);
                    for(int j=0;j<4;++j) for(int k=0;k<3;++k)
                    {
                        const bool on=(i*17+f*7+bays)%5==0 && (i+j*3+k*5)%11!=0;
                        building.box(u+.755f+.58f*float(j),y+.735f*(float(k)-1),z-.16f,
                            .543f,.69f,.04f,on?amber*.58f:glass*(.7f+.11f*float((i+j+k)%5)));
                    }
                }
            }
            for(float side : {-1.f,1.f})
                for(int i=0;i<5;++i)
                    building.box(x+side*width*.5f,height*.5f,z+float(i)*2.8f,.3f,height,.34f,finish*.68f);
        }
        void stack(float x,float z,float h)
        {
            auto& chimney=item("Chimney",{x,0,z});
            for(int i=0;i<12;++i)
            {
                float a=float(i)/12.f,b=float(i+1)/12.f;
                chimney.tube(x,z,h*a,h*b,1.6f-.86f*a,1.6f-.86f*b,(i>7&&i%2==0)?cement*2:brick);
                chimney.tube(x,z,h*b-.17f,h*b,1.65f-.86f*b,1.65f-.86f*b,iron);
            }
        }
        void locomotive(float z)
        {
            auto& train=item("Switch engine",{0,0,z+4});
            constexpr V paint{.315f,.046f,.024f}, band{.88f,.52f,.09f}, tyre{.015f,.018f,.02f};
            // Static shunting engine, recessed radiator grille and front coupler.
            train.box(0,.69f,z+4,2.52f,.47f,8,tyre);
            train.box(0,1.04f,z+4,3.04f,.31f,8.48f,paint);
            train.box(0,1.24f,z+4,3.08f,.1f,8.52f,snow);
            train.box(0,2.14f,z+3.46f,2.21f,1.84f,5.86f,paint);
            train.box(0,3.12f,z+3.46f,2.23f,.13f,5.88f,snow);
            train.box(0,2.2f,z+.51f,1.76f,1.25f,.095f,tyre);
            for (int j=0;j<13;++j) train.box(0,1.66f+.087f*float(j),z+.45f,1.64f,.04f,.08f,iron*1.7f);
            train.box(0,2.78f,z+6.46f,2.85f,3.17f,2.54f,paint);
            train.box(0,4.42f,z+6.46f,3.16f,.19f,3.06f,iron);
            train.box(0,4.55f,z+6.46f,3.11f,.12f,3.04f,snow);
            train.tube(0,z+4.22f,3,3.91f,.19f,.19f,tyre);
            train.box(0,.71f,z-.39f,.46f,.37f,.71f,iron);
            for (float side : {-1.f,1.f})
            {
                train.box(side*.68f,3.66f,z+5.15f,1.11f,1,.09f,iron);
                train.box(side*.68f,3.66f,z+5.08f,.99f,.87f,.1f,glass);
                train.box(side*1.01f,.43f,z+4,.22f,.75f,7.6f,tyre);
                train.box(side*.99f,.82f,z-.38f,.46f,.31f,.29f,tyre);
                train.box(side*.88f,1.42f,z+.4f,.35f,.29f,.19f,iron);
                train.box(side*.88f,1.42f,z+.29f,.23f,.17f,.04f,amber*1.8f);
                train.box(side*1.28f,1.72f,z,.05f,1,.05f,band);
                train.beam({side*1.28f,2.21f,z},{side*1.28f,2.21f,z+5},.053f,band);
                for(int j=0;j<4;++j)
                {
                    float x=side*(.14f+.335f*float(j));
                    train.beam({x,.9f,z-.255f},{x+.19f*side,1.18f,z-.255f},.116f,band);
                }
            }
        }
        void spruce(float x,float z,float h)
        {
            auto& trees=item("Spruce",{x,0,z});
            trees.tube(x,z,0,h,.14f,.03f,brick*.42f);
            for(int i=0;i<8;++i)
            {
                const float f=float(i)/8;
                const float start=h*(.12f+f*.79f),size=h*(.24f-.18f*f);
                for(int j=0;j<11;++j)
                {
                    float angle=2.4f*float(i)+float(j)*.5712f;
                    V radial{std::cos(angle),0,std::sin(angle)};
                    V tangent{radial.z,0,-radial.x};
                    V a={x,start+h*.15f,z};
                    V b=V{x,start,z}+radial*(size*(.92f+.12f*std::sin(float(j*17+i))));
                    V d=tangent*(size*.215f);
                    trees.quad(a-d*.15f,b-d,b+d,a+d*.15f,{.025f,.061f,.047f});
                    V cap=V{0,.05f,0};
                    V tip=a+(b-a)*.86f+cap;
                    trees.quad(a+cap-d*.13f,tip-d*.83f,tip+d*.83f,a+cap+d*.13f,snow*.72f);
                    trees.beam(a,b,.05f,iron);
                }
            }
        }
        void edgeDetails()
        {
            locomotive(5.3f);
            spruce(-7.3f,-6.8f,7.8f);
            spruce(-9.4f,-4.f,5.4f);
            spruce(7,1.5f,6.6f);
            spruce(5,19,8.4f);
            // Concrete barriers and aging timber fencing.
            for(int i=0;i<7;++i)
            {
                const float z=-13.f+float(i)*2.65f;
                auto& fence=item("Fence",{-5.65f,0,z});
                fence.box(-5.65f,.42f,z,.47f,.84f,2.51f,cement);
                fence.box(-5.65f,.86f,z,.48f,.08f,2.49f,snow);
                fence.box(-5.66f,1.49f,z-1.28f,.095f,2.98f,.1f,iron);
                for(int j=0;j<10;++j)
                    fence.box(-5.68f,1.68f,z-1.14f+.258f*float(j),.13f,1.66f+.2f*std::sin(float(i*7+j)),.218f,
                        V{.16f,.102f,.06f}*(.68f+.28f*std::cos(float(i*3+j))));
                for(float y : {1.f,2.25f})
                    fence.box(-5.58f,y,z,.1f,.12f,2.65f,iron);
            }
        }
        Yard()
        {
            edgeDetails();
            ground.box(slabCenter.x,slabCenter.y,slabCenter.z,slabSize.x,slabSize.y,slabSize.z,snow);
            for(float x : {-1.02f,1.02f})
            {
                ground.box(x,-.011f,0,.68f,.022f,56,cement*.64f);
                for(int i=-55;i<56;++i)
                {
                    float z=.5f*float(i);
                    float offset=.09f*std::sin(34.56f*z);
                    ground.box(x+offset,-.004f,z,.76f,.015f,.51f,cement*(.88f+offset));
                }
            }
            for(int i=-36;i<=36;++i)
                yard.box(0,.007f,.74f*float(i),2.95f,.028f,.23f,{.127f,.083f,.057f});
            mill(-16,1,6,3,brick);
            mill(16,6,6,2,cement*.83f);
            mill(-7,28,8,2,cement*.7f);
            mill(19,37,8,4,brick);
            stack(-6,40,25); stack(-1,43,22); stack(23,52,29);
            for(int i=-7;i<=7;++i)
                item("Warehouse",{12.f*float(i),0,76+float((i*i)%6)}).box(12.f*float(i),3,76+float((i*i)%6),12,8+float((i*i)%11),15,cement*.56f);
            // Enclosed transfer gallery spanning the rail approach.
            auto& gallery=item("Transfer bridge",{0,0,14});
            gallery.box(0,7.5f,14,17,2.5f,3,iron);
            gallery.box(0,8.85f,14,17.4f,.22f,3.3f,snow);
            for(int i=-6;i<=6;++i)
            {
                float x=float(i);
                gallery.box(x,7.5f,12.46f,.9f,1.52f,.1f,glass);
                gallery.beam({x-.5f,6.32f,12.3f},{x+.5f,8.66f,12.3f},.12f,iron);
            }
            for(float x : {-5.6f,5.6f})
            {
                gallery.box(x,3.15f,14,.32f,6.3f,.5f,iron);
                gallery.beam({x,4,14},{x*.62f,6.3f,14},.23f,iron);
                gallery.box(x,.45f,14,.9f,.92f,.9f,cement);
            }
            for(float x : {-1.02f,1.02f})
                yard.box(x,.034f,0,.1f,.075f,56,iron);
            for(int i=0;i<3;++i)
            {
                float x=5.1f+.5f*float(i), z=-9+6.6f*float(i);
                auto& freight=item("Freight",{x,0,z});
                freight.box(x,1.24f,z,2.5f,2.5f,5.9f,iron);
                freight.box(x,2.53f,z,2.54f,.1f,5.94f,snow);
                for(float dx : {-1.22f,-.21f,.21f,1.22f})
                    freight.box(x+dx,1.25f,z-2.99f,.064f,2.47f,.08f,iron);
                for(int j=0;j<20;++j) freight.box(x-1.25f,1.26f,z-2.8f+.29f*float(j),.105f,2.44f,.06f,iron);
            }
            for(int i=0;i<4;++i)
            {
                float z=-11+12*float(i);
                auto& pole=item("Lamp",{-4.3f,0,z});
                pole.box(-4.3f,3.45f,z,.14f,6.9f,.14f,iron);
                pole.box(-4.3f,6.44f,z,1.68f,.11f,.15f,iron);
                pole.beam({-4.3f,4.7f,z},{-3.1f,5.3f,z},.095f,iron);
                pole.box(-3.1f,5.32f,z,.75f,.14f,.38f,iron);
                pole.box(-3.1f,5.22f,z,.65f,.085f,.32f,amber*3);
                if(i==3) break;
                auto& wire=item("Overhead lines",{-4.3f,6.48f,z+6});
                for(float x : {-5.f,-3.6f}) for(int j=0;j<12;++j)
                {
                    auto cable=[=](float t){return V{x,6.48f-2.6f*t*(1-t),z+t*12};};
                    wire.beam(cable(float(j)/12),cable(float(j+1)/12),.027f,iron);
                }
            }
        }
    };
}
