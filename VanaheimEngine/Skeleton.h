#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>

// Portable glTF-space sampling. The renderer converts handedness at the vertex boundary.
namespace Skeletal
{
using Vec=std::array<float,4>;
struct Pose
{
    Vec t{}, q{0,0,0,1}, s{1,1,1,0};
};
struct Matrix
{
    // Three rows of an affine column-vector transform.
    Vec row[3]={{1,0,0,0},{0,1,0,0},{0,0,1,0}};
};
struct Bone
{
    int parent=-1;
    Pose rest;
    Matrix inverseBind;
};
struct Weights
{
    uint16_t joint[4]{};
    Vec weight{};
};
struct Key { float time=0; Vec value{}; };
enum Path { Translation, Rotation, Scale };
struct Track
{
    int bone=0, path=Translation;
    bool step=false;
    std::vector<Key> keys;
};
struct Clip
{
    std::string name;
    std::vector<Track> tracks;
    float duration=0;
};
struct Rig
{
    std::vector<Bone> bones;
    std::vector<Weights> influences;
    std::vector<Clip> clips;
};
struct Playback
{
    int clip=0;
    float speed=1, start=0;
    bool loop=true;
    int response=-1; // optional second state, disabled on legacy scenes
    float radius=6.f, fade=.35f, marker=.25f;
};
inline void Check(bool valid,const char* why)
{
    if(!valid) throw std::runtime_error(why);
}
inline float Dot(const Vec& a,const Vec& b)
{
    return a[0]*b[0]+a[1]*b[1]+a[2]*b[2]+a[3]*b[3];
}
inline bool Finite(const Vec& v)
{
    for(float x:v) if(!std::isfinite(x) || std::abs(x)>1.e6f)return false;
    return true;
}
inline Vec Unit(Vec v)
{
    const float d=Dot(v,v);
    Check(d>1.e-12f && std::isfinite(d),"Invalid rotation");
    const float inv=1.f/std::sqrt(d);
    for(auto& x:v)x*=inv;
    return v;
}
inline Matrix Local(const Pose& p)
{
    const float x=p.q[0],y=p.q[1],z=p.q[2],w=p.q[3];
    Matrix m;
    m.row[0]={1-2*(y*y+z*z),2*(x*y-z*w),2*(x*z+y*w),p.t[0]};
    m.row[1]={2*(x*y+z*w),1-2*(x*x+z*z),2*(y*z-x*w),p.t[1]};
    m.row[2]={2*(x*z-y*w),2*(y*z+x*w),1-2*(x*x+y*y),p.t[2]};
    for(auto& r:m.row)for(int j=0;j<3;++j)r[j]*=p.s[j];
    return m;
}
inline Matrix Compose(const Matrix& a,const Matrix& b)
{
    Matrix m;
    for(int i=0;i<3;++i)for(int j=0;j<4;++j)
        m.row[i][j]=a.row[i][0]*b.row[0][j]+a.row[i][1]*b.row[1][j]+
            a.row[i][2]*b.row[2][j]+(j==3?a.row[i][3]:0.f);
    return m;
}
inline bool NormalMatrix(const Matrix& m,Matrix& n)
{
    for(int i=0;i<3;++i){
        const auto& a=m.row[(i+1)%3];
        const auto& b=m.row[(i+2)%3];
        n.row[i]={a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0],0};
    }
    const float det=Dot(m.row[0],n.row[0]);
    if(!std::isfinite(det) || std::abs(det)<1.e-12f)return false;
    for(auto& r:n.row)for(float& x:r)x/=det;
    return true;
}
inline void ValidateValue(Vec& v,int path)
{
    Check(Finite(v),"Invalid animation value");
    if(path==Rotation)v=Unit(v);
    if(path==Scale)for(int j=0;j<3;++j)Check(v[j]>.0001f,"Expected positive joint scale");
}
inline void Validate(Rig& rig,size_t count)
{
    Check(!rig.bones.empty() && rig.bones.size()<=128 && rig.clips.size()<=32,"Rig limit");
    Check(count>0 && count<=100000 && rig.influences.size()==count,"Skin vertex count");
    int index=0;
    for(auto& b:rig.bones){
        Check(b.parent>=-1 && b.parent<index,"Skeleton must be parent first");
        ++index;
        ValidateValue(b.rest.t,Translation);
        ValidateValue(b.rest.q,Rotation);
        ValidateValue(b.rest.s,Scale);
        Matrix normal;
        for(auto& r:b.inverseBind.row)Check(Finite(r),"Invalid inverse bind");
        Check(NormalMatrix(b.inverseBind,normal),"Singular inverse bind");
    }
    for(auto& w:rig.influences){
        float sum=0;
        for(int j=0;j<4;++j){
            Check(w.joint[j]<rig.bones.size() && w.weight[j]>=0 && w.weight[j]<=1,"Invalid skin influence");
            sum+=w.weight[j];
        }
        Check(sum>1.e-6f,"Vertex has no skin weight");
        for(float& x:w.weight)x/=sum;
    }
    size_t total=0;
    for(auto& clip:rig.clips){
        Check(!clip.tracks.empty() && clip.tracks.size()<=384 && clip.name.size()<=255,"Invalid clip");
        bool used[128][3]{};
        clip.duration=0;
        for(auto& track:clip.tracks){
            Check(track.bone>=0 && size_t(track.bone)<rig.bones.size() &&
                track.path>=Translation && track.path<=Scale && !used[track.bone][track.path],"Invalid or duplicate channel");
            used[track.bone][track.path]=true;
            Check(!track.keys.empty() && track.keys.size()<=100000-total,"Keyframe limit");
            total+=track.keys.size();
            float last=-1;
            for(auto& key:track.keys){
                Check(key.time>=0 && key.time>last && key.time<=86400,"Invalid key times");
                ValidateValue(key.value,track.path);
                last=key.time;
            }
            clip.duration=(std::max)(clip.duration,last);
        }
    }
}
inline bool Valid(const Rig& rig,const Playback& p)
{
    if(p.response< -1 || (p.response>=0 && (size_t(p.response)>=rig.clips.size() ||
        p.response==p.clip || rig.clips[p.response].duration<=0)))return false;
    if(!(p.radius>=.1f && p.radius<=100.f && p.fade>=0 && p.fade<=3 &&
         p.marker>=.01f && p.marker<=1.f))return false;
    return p.speed>=0 && p.speed<=4 && p.start>=0 && (rig.clips.empty()?
        p.clip==0 && p.start==0 : p.clip>=0 && size_t(p.clip)<rig.clips.size() && p.start<=rig.clips[p.clip].duration);
}
inline float Advance(float t,float dt,const Clip& clip,const Playback& p)
{
    if(clip.duration<=0)return 0;
    if(!(dt>0) || !std::isfinite(dt) || p.speed==0)return t;
    const double end=double(t)+double(dt)*p.speed;
    return p.loop?float(std::fmod(end,double(clip.duration))):float((std::min)(end,double(clip.duration)));
}
// Two independent clocks allow a transition to reverse without a pose jump.
// Edges and the clip marker are one-tick events, consumed by the Play host.
struct Controller
{
    bool active=false, entered=false, exited=false, marked=false;
    float phase=0, time=0;
    float Weight()const { return phase*phase*(3.f-2.f*phase); }
    bool InRange(const Playback& p,float distance)const
    {
        return distance>=0 && distance<=p.radius*(active?1.125f:1.f);
    }
    bool Tick(const Rig& rig,const Playback& p,float dt,bool requested)
    {
        entered=exited=marked=false;
        if(p.response<0 || !(dt>0) || !std::isfinite(dt) || p.speed==0)return false;
        entered=requested && !active;
        exited=!requested && active;
        active=requested;
        if(!active && phase==0)return false;
        const float before=phase;
        const float delta=p.fade>0?dt/p.fade:1.f;
        phase=std::clamp(phase+(active?delta:-delta),0.f,1.f);
        if(phase==0){time=0;return true;}
        const auto& clip=rig.clips[p.response];
        const float prev=time;
        time=Advance(time,dt,clip,p);
        const float cue=p.marker*clip.duration;
        // A tick can straddle the loop seam, including a marker at 100%.
        const bool wrapped=p.loop && double(prev)+double(dt)*p.speed>=clip.duration;
        marked=active && (wrapped?(prev<cue || time>=cue || double(dt)*p.speed>=clip.duration)
                                     :(prev<cue && time>=cue));
        return before!=phase || time!=prev;
    }
};
inline Vec Interpolate(const Vec& from,const Vec& to,float u,bool rotation)
{
    float a=1-u,b=u;
    if(rotation){
        const float cosine=Dot(from,to);
        if(std::abs(cosine)<.9995f){
            const float angle=std::acos(std::abs(cosine));
            const float inv=1.f/std::sin(angle);
            a=std::sin(a*angle)*inv;
            b=std::sin(b*angle)*inv;
        }
        if(cosine<0)b=-b;
    }
    Vec result{};
    for(int j=0;j<4;++j)result[j]=from[j]*a+to[j]*b;
    return rotation?Unit(result):result;
}
inline Vec Sample(const Track& track,float t)
{
    const auto& keys=track.keys;
    if(t<=keys.front().time)return keys.front().value;
    if(t>=keys.back().time)return keys.back().value;
    const auto it=std::upper_bound(keys.begin(),keys.end(),t,[](float time,const Key& k){return time<k.time;});
    const auto& prev=*(it-1);
    if(track.step)return prev.value;
    const float u=(t-prev.time)/(it->time-prev.time);
    return Interpolate(prev.value,it->value,u,track.path==Rotation);
}
struct Palette
{
    std::vector<Pose> poses,responsePose;
    std::vector<Matrix> global,skin,normal;
    static void SampleLocals(std::vector<Pose>& local,const Rig& rig,int clip,float time)
    {
        local.resize(rig.bones.size());
        for(size_t i=0;i<local.size();++i)local[i]=rig.bones[i].rest;
        if(!rig.clips.empty())for(const auto& track:rig.clips[clip].tracks){
            auto& p=local[track.bone];
            auto& value=track.path==Rotation?p.q:track.path==Scale?p.s:p.t;
            value=Sample(track,time);
        }
    }
    bool Evaluate(const Rig& rig,int clip,float time,int response=-1,float second=0,float weight=0)
    {
        if(!std::isfinite(time) || clip<0 || (rig.clips.empty()?clip!=0:size_t(clip)>=rig.clips.size()))return false;
        if(!(weight>=0 && weight<=1) || (weight>0 && (response<0 ||
           size_t(response)>=rig.clips.size() || !std::isfinite(second))))return false;
        const size_t count=rig.bones.size();
        global.resize(count);skin.resize(count);normal.resize(count);
        if(weight==1)SampleLocals(poses,rig,response,second);
        else SampleLocals(poses,rig,clip,time);
        if(weight>0 && weight<1){
            SampleLocals(responsePose,rig,response,second);
            for(size_t i=0;i<count;++i){
                auto& pose=poses[i];
                const auto& target=responsePose[i];
                pose.t=Interpolate(pose.t,target.t,weight,false);
                pose.q=Interpolate(pose.q,target.q,weight,true);
                pose.s=Interpolate(pose.s,target.s,weight,false);
            }
        }
        for(size_t i=0;i<count;++i){
            const auto& bone=rig.bones[i];
            const auto m=Local(poses[i]);
            global[i]=bone.parent<0?m:Compose(global[bone.parent],m);
            skin[i]=Compose(global[i],bone.inverseBind);
            for(auto& r:skin[i].row)if(!Finite(r))return false;
            if(!NormalMatrix(skin[i],normal[i]))return false;
        }
        return true;
    }
    void Deform(const Weights& w,const Vec& p,const Vec& n,Vec& position,Vec& direction)const
    {
        position={};direction={};
        for(int k=0;k<4;++k){
            const float factor=w.weight[k];
            if(factor==0)continue;
            const auto idx=w.joint[k];
            for(int j=0;j<3;++j){
                position[j]+=factor*Dot(skin[idx].row[j],p);
                direction[j]+=factor*Dot(normal[idx].row[j],n);
            }
        }
        const float len=Dot(direction,direction);
        if(len>1.e-12f && std::isfinite(len)){
            const float inv=1.f/std::sqrt(len);
            for(auto& x:direction)x*=inv;
        }else direction=n;
    }
};
}
