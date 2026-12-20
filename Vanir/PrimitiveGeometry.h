#pragma once
#include <cmath>
#include <cstdint>
#include <vector>

namespace Blockout {
enum Shape { Cube, Sphere, Cylinder, Capsule, Cone, Plane, Square, Circle, Count };
inline constexpr const char* names[]={"Cube","Sphere","Cylinder","Capsule","Cone","Plane","Square","Circle"};
struct Point { float x,y,z; };
struct Vertex { Point position,normal; float u,v; };
struct Geometry {
    std::vector<Vertex> vertices;
    std::vector<uint32_t> indices;
    uint32_t Add(Point p,Point n,float u,float v){
        vertices.push_back({p,n,u,v});
        return static_cast<uint32_t>(vertices.size()-1);
    }
    void Triangle(uint32_t a,uint32_t b,uint32_t c){indices.insert(indices.end(),{a,b,c});}
};

inline float Snap(float v,float step){return step>0.f?std::round(v/step)*step:v;}

// Metres, Y up. Flat shapes have two independently lit sides.
inline Geometry Generate(Shape kind){
    Geometry g;
    constexpr uint32_t segments=24;
    constexpr float pi=3.14159265359f;
    if(kind==Cube || kind==Plane || kind==Square){
        for(int axis=0;axis<3;++axis){
            if(kind!=Cube && axis!=(kind==Plane?1:2))continue;
            for(float sign:{-1.f,1.f}){
                const auto first=static_cast<uint32_t>(g.vertices.size());
                float normal[3]{};
                normal[axis]=sign;
                for(int i=0;i<4;++i){
                    const float u=float(i==1 || i==2),v=float(i>=2);
                    float p[3]{};
                    p[axis]=kind==Cube?.5f*sign:0.f;
                    p[(axis+1)%3]=(u-.5f)*sign;
                    p[(axis+2)%3]=v-.5f;
                    g.Add({p[0],p[1],p[2]},{normal[0],normal[1],normal[2]},u,1-v);
                }
                g.Triangle(first,first+1,first+2);
                g.Triangle(first,first+2,first+3);
            }
        }
        return g;
    }
    // Sweep a bottom-to-top profile, splitting cap normals and UV seams.
    uint32_t previous=0;
    float lastRadius=-1;
    auto ring=[&](float radius,float y,float radial,float ny,float v){
        const auto first=static_cast<uint32_t>(g.vertices.size());
        for(uint32_t j=0;j<=segments;++j){
            const float u=float(j)/segments,angle=2*pi*u;
            const float x=std::cos(angle),z=std::sin(angle);
            const auto index=g.Add({radius*x,y,radius*z},{radial*x,ny,radial*z},u,v);
            if(!j || lastRadius<0)continue;
            if(lastRadius>0)g.Triangle(previous+j-1,index-1,previous+j);
            if(radius>0)g.Triangle(previous+j,index-1,index);
        }
        previous=first;
        lastRadius=radius;
    };
    if(kind==Sphere || kind==Capsule){
        for(int i=-6;i<=6;++i){
            const float a=pi*float(i)/12.f;
            const float r=std::abs(i)==6?0.f:std::cos(a),n=std::sin(a);
            const float h=kind==Capsule?.5f:0.f;
            const float y=.5f*n+(i>0?h:-h);
            ring(.5f*r,y,r,n,.5f-y/(1+2*h));
            if(i==0 && h>0)ring(.5f,h,1,0,.25f);
        }
    }else{
        if(kind!=Circle){
            const float slope=kind==Cone?1.f/std::sqrt(5.f):0.f;
            ring(.5f,-.5f,kind==Cone?2*slope:1.f,slope,1);
            ring(kind==Cone?0.f:.5f,.5f,kind==Cone?2*slope:1.f,slope,0);
        }
        for(float sign:{-1.f,1.f}){
            if(kind==Cone && sign>0)continue;
            const bool flat=kind==Circle;
            const float h=flat?0.f:.5f*sign;
            const Point normal=flat?Point{0,0,sign}:Point{0,sign,0};
            const auto center=g.Add({0,h,0},normal,.5f,.5f);
            for(uint32_t j=0;j<=segments;++j){
                const float a=2*pi*float(j)/segments;
                const float x=.5f*std::cos(a),b=.5f*std::sin(a)*sign;
                const auto edge=g.Add(flat?Point{x,b,0}:Point{x,h,-b},normal,x+.5f,b+.5f);
                if(j)g.Triangle(center,edge-1,edge);
            }
        }
    }
    return g;
}
}
