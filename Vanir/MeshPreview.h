#pragma once
#include "StaticAsset.h"
#include <algorithm>
#include <future>
#include <map>

namespace Preview {
struct Face {
    ImVec2 points[3];
    float depth=0;
    ImU32 color=0;
};
using Image=std::vector<Face>;

// Build a small orthographic illustration from actual triangles off the UI thread.
inline Image Build(const std::filesystem::path& path)
{
    using namespace DirectX;
    Image faces;
    const auto model=Assets::Decode(path);
    float minX=FLT_MAX,minY=FLT_MAX,maxX=-FLT_MAX,maxY=-FLT_MAX;
    auto view=XMMatrixRotationY(-.64f)*XMMatrixRotationX(.38f);
    size_t count=0;
    for(const auto& part:model.parts)count+=part.indices.size()/3;
    const size_t stride=1+count/1000;
    for(const auto& part:model.parts){
        for(size_t i=0;i+2<part.indices.size();i+=stride*3){
            Face face;
            XMVECTOR v[3];
            for(int j=0;j<3;j++){
                auto p=part.vertices.at(part.indices.at(i+j)).Position;
                v[j]=XMVector3TransformCoord(XMVectorSet(p.x,p.y,p.z,1),view);
                auto& q=face.points[j];
                q={XMVectorGetX(v[j]),-XMVectorGetY(v[j])};
                minX=(std::min)(minX,q.x);maxX=(std::max)(maxX,q.x);
                minY=(std::min)(minY,q.y);maxY=(std::max)(maxY,q.y);
                face.depth+=XMVectorGetZ(v[j]);
            }
            auto n=XMVector3Normalize(XMVector3Cross(XMVectorSubtract(v[1],v[0]),XMVectorSubtract(v[2],v[0])));
            const auto light=XMVector3Normalize(XMVectorSet(-.4f,.9f,-.5f,0));
            int shade=int(110*std::abs(XMVectorGetX(XMVector3Dot(n,light))));
            face.color=IM_COL32(44+shade,91+shade,134+shade,255);
            faces.push_back(face);
        }
    }
    const float span=(std::max)(maxX-minX,maxY-minY);
    if(!(span>0.f))return {};
    for(auto& f:faces)for(auto& q:f.points){
        q.x=.5f+.96f*(q.x-(minX+maxX)*.5f)/span;
        q.y=.5f+.96f*(q.y-(minY+maxY)*.5f)/span;
    }
    std::sort(faces.begin(),faces.end(),[](const Face& a,const Face& b){return a.depth>b.depth;});
    return faces;
}
class Cache {
    std::map<std::filesystem::path,Image> images;
    std::future<Image> pending;
    std::filesystem::path loading;
public:
    void Clear(){images.clear();loading.clear();}
    bool Draw(const std::filesystem::path& path,ImVec2 start,float size){
        if(pending.valid() && pending.wait_for(std::chrono::seconds(0))==std::future_status::ready){
            try{
                auto image=pending.get();
                if(!loading.empty())images[loading]=std::move(image);
            }catch(const std::exception&){if(!loading.empty())images[loading]={};}
        }
        auto it=images.find(path);
        if(it==images.end()){
            if(!pending.valid() && images.size()<48){
                loading=path;
                pending=std::async(std::launch::async,[path]{return Build(path);});
            }
            return false;
        }
        if(it->second.empty())return false;
        auto at=[=](ImVec2 p){return ImVec2(start.x+p.x*size,start.y+p.y*size);};
        auto* draw=ImGui::GetWindowDrawList();
        const auto flags=draw->Flags;
        draw->Flags&=~ImDrawListFlags_AntiAliasedFill;
        for(const auto& face:it->second)
            draw->AddTriangleFilled(at(face.points[0]),at(face.points[1]),at(face.points[2]),face.color);
        draw->Flags=flags;
        return true;
    }
};
}