#pragma once
#include <cstdint>
#include <ostream>
#include <vector>
#include <utility>

namespace CinematicAvi {
constexpr unsigned Width=320, Height=180, Fps=10, IntervalMs=1000/Fps, MaxFrames=100;
constexpr unsigned FrameBytes=Width*Height*3; // 320x3-byte rows already DWORD aligned.
using Frame=std::vector<std::uint8_t>;
struct Sample { Frame bgr; std::uint32_t elapsedMs; };

inline void Tag(std::ostream& out,const char* s){out.write(s,4);}
inline void U32(std::ostream& out,std::uint32_t value){
    const char b[]={static_cast<char>(value),static_cast<char>(value>>8),
                    static_cast<char>(value>>16),static_cast<char>(value>>24)};
    out.write(b,4);
}

inline bool Write(std::ostream& out,const std::vector<Sample>& samples,
                  const std::vector<unsigned>& slots){
    if(slots.empty() || slots.size()>MaxFrames)return false;
    for(const auto i:slots)if(i>=samples.size() || samples[i].bgr.size()!=FrameBytes)return false;
    const auto n=static_cast<std::uint32_t>(slots.size()), data=n*(8+FrameBytes);
    Tag(out,"RIFF"); U32(out,4+200+12+data+8+n*16); Tag(out,"AVI ");
    Tag(out,"LIST"); U32(out,192); Tag(out,"hdrl");
    Tag(out,"avih"); U32(out,56);
    for(const std::uint32_t v:{1000000/Fps,FrameBytes*Fps,0u,0x10u,n,0u,1u,FrameBytes,
                                Width,Height,0u,0u,0u,0u})U32(out,v);
    Tag(out,"LIST"); U32(out,116); Tag(out,"strl");
    Tag(out,"strh"); U32(out,56); Tag(out,"vids"); Tag(out,"DIB ");
    for(const std::uint32_t v:{0u,0u,0u,1u,Fps,0u,n,FrameBytes,0xffffffffu,0u,0u,Width|(Height<<16)})U32(out,v);
    Tag(out,"strf"); U32(out,40);
    for(const std::uint32_t v:{40u,Width,Height,0x00180001u,0u,FrameBytes,0u,0u,0u,0u})U32(out,v);
    Tag(out,"LIST"); U32(out,4+data); Tag(out,"movi");
    for(const auto i:slots){
        Tag(out,"00db"); U32(out,FrameBytes);
        out.write(reinterpret_cast<const char*>(samples[i].bgr.data()),FrameBytes);
    }
    Tag(out,"idx1"); U32(out,n*16);
    for(unsigned i=0;i<n;++i){
        Tag(out,"00db"); U32(out,0x10); U32(out,4+i*(8+FrameBytes)); U32(out,FrameBytes);
    }
    return out.good();
}

struct Timeline {
    std::vector<Sample> samples;
    std::vector<unsigned> slots;
    bool NeedsFrame(unsigned elapsedMs)const{
        return slots.size()<MaxFrames && elapsedMs/IntervalMs>=slots.size();
    }
    bool Record(Frame frame,unsigned elapsedMs){
        if(!NeedsFrame(elapsedMs) || frame.size()!=FrameBytes)return false;
        const auto due=elapsedMs/IntervalMs;
        const auto slot=due<MaxFrames?due:MaxFrames-1;
        if(!samples.empty())
            while(slots.size()<slot)slots.push_back(static_cast<unsigned>(samples.size()-1));
        samples.push_back({std::move(frame),elapsedMs});
        slots.push_back(static_cast<unsigned>(samples.size()-1));
        return true;
    }
    void Finish(unsigned elapsedMs){
        const auto due=elapsedMs/IntervalMs;
        while(!slots.empty() && slots.size()<MaxFrames && slots.size()<due)
            slots.push_back(slots.back());
    }
};
}
