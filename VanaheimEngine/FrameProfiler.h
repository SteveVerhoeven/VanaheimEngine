#pragma once
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <locale>

// Single-threaded frame history. GPU queries can finish several frames later.
namespace Profiling {
using Clock = std::chrono::steady_clock;
using Id = std::uint64_t;
struct Sample {
    Id id=0, indices=0;
    double update=0, render=0, ui=0, present=0, gpu=-1;
    unsigned draws=0, shadows=0, culled=0, fixedSteps=0, shadowCulled=0;
    std::int32_t status=0;
    bool playing=false;
    double Total() const { return update+render+ui+present; }
};

struct Summary {
    double mean=0, p95=0, peak=0;
    unsigned slow=0;
};

class History {
public:
    static constexpr unsigned Capacity=240;
private:
    std::array<Sample,Capacity> samples{};
    static unsigned Slot(Id id){ return static_cast<unsigned>((id-1)%Capacity); }
    Id next=1;
    unsigned count=0;
public:
    static constexpr double Budget=1000.0/60;
    unsigned Count() const { return count; }
    Id NextId() const { return next; }
    // Logical index 0 is the oldest retained frame.
    const Sample& At(unsigned index) const { return samples[Slot(next-count+index)]; }
    const Sample& Latest() const { return At(count-1); }
    void Clear() { count=0; } // Never reuse an outstanding query's ID.
    void Append(Sample sample){
        sample.id=next++;
        samples[Slot(sample.id)]=sample;
        if(count<Capacity)++count;
    }
    void ResolveGpu(Id id,double ms){
        if(id<next-count || id>=next || ms<0 || !std::isfinite(ms))return;
        samples[Slot(id)].gpu=ms;
    }
    Summary Stats() const {
        Summary result;
        if(!count)return result;
        std::array<double,Capacity> values;
        for(unsigned i=0;i<count;++i){
            values[i]=At(i).Total();
            result.mean+=values[i];
            if(values[i]>Budget)++result.slow;
        }
        result.mean/=count;
        std::sort(values.begin(),values.begin()+count);
        result.p95=values[(95*count-1)/100];
        result.peak=values[count-1];
        return result;
    }
    bool Save(const char* path) const {
        if(!count)return false;
        std::ofstream out(path);
        if(!out)return false;
        out.imbue(std::locale::classic());
        out<<"frame,mode,cpu_ms,update_ms,render_ms,ui_ms,present_ms,gpu_ms,fixed_steps,draws,indices,shadow_draws,culled,present_status,shadow_culled\n"
           <<std::fixed<<std::setprecision(6);
        for(unsigned i=0;i<count;++i){
            const auto& s=At(i);
            out<<s.id<<','<<(s.playing?"play":"editor")<<','<<s.Total()<<','<<s.update
               <<','<<s.render<<','<<s.ui<<','<<s.present<<',';
            if(s.gpu>=0)out<<s.gpu;
            out<<','<<s.fixedSteps<<','<<s.draws<<','<<s.indices<<','<<s.shadows
               <<','<<s.culled<<','<<s.status<<','<<s.shadowCulled<<'\n';
        }
        out.close();
        return out.good();
    }
};

// Each boundary takes one timestamp. No allocations or GPU synchronization.
class FrameProfiler {
    Clock::time_point boundary{};
    double Elapsed(Clock::time_point now){
        const auto delta=now-boundary;
        boundary=now;
        return std::chrono::duration<double,std::milli>(delta).count();
    }
public:
    History history;
    Sample current;
    void Begin(Clock::time_point now=Clock::now()){
        current={};
        boundary=now;
    }
    void Render(Clock::time_point now=Clock::now()){ current.update=Elapsed(now); }
    void UI(Clock::time_point now=Clock::now()){ current.render=Elapsed(now); }
    void Present(Clock::time_point now=Clock::now()){ current.ui=Elapsed(now); }
    void Finish(Clock::time_point now=Clock::now()){
        current.present=Elapsed(now);
        history.Append(current);
    }
};
}
