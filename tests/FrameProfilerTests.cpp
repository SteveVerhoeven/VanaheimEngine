#include "FrameProfiler.h"
#include <cassert>
#include <cstdio>
#include <iostream>
#include <string>

int main(){
    using namespace Profiling;
    using namespace std::chrono;
    FrameProfiler profiler;
    auto& h=profiler.history;
    assert(!h.Count() && h.Stats().mean==0 && !h.Save("empty.csv"));
    const Clock::time_point start{};
    profiler.Begin(start);
    profiler.Render(start+milliseconds(1));
    profiler.UI(start+milliseconds(3));
    profiler.Present(start+milliseconds(6));
    profiler.current.playing=true;
    profiler.current.indices=5000000000ULL;
    profiler.current.status=-1;
    profiler.current.shadowCulled=17;
    profiler.Finish(start+milliseconds(10));
    const auto& s=h.Latest();
    assert(s.id==1 && s.update==1 && s.render==2 && s.ui==3 && s.present==4);
    assert(s.Total()==10 && s.gpu<0);
    h.Append({});
    assert(h.Latest().shadowCulled==0);
    h.ResolveGpu(1,2.25);
    h.ResolveGpu(2,-1);
    h.ResolveGpu(2,std::nan(""));
    assert(h.At(0).gpu==2.25 && h.Latest().gpu<0);
    assert(!h.Save("."));
    const char* path="profile-test-output.csv";
    assert(h.Save(path));
    {
        std::ifstream input(path);
        std::string line;
        assert(std::getline(input,line) && line.find("present_status,shadow_culled")!=std::string::npos);
        assert(std::getline(input,line) && line=="1,play,10.000000,1.000000,2.000000,3.000000,4.000000,2.250000,0,0,5000000000,0,0,-1,17");
        assert(std::getline(input,line) && line.find("2,editor,")==0 && line.find(",,")!=std::string::npos);
        assert(!std::getline(input,line));
    }
    std::remove(path);
    h.Clear();
    assert(h.NextId()==3 && h.Count()==0);
    for(unsigned i=1;i<=20;++i){
        Sample item;
        item.render=i;
        h.Append(item);
    }
    auto stats=h.Stats();
    assert(stats.p95==19 && stats.peak==20 && stats.slow==4 && stats.mean==10.5);
    for(unsigned i=0;i<History::Capacity;++i)h.Append({});
    assert(h.Count()==History::Capacity && h.At(0).id==23);
    h.ResolveGpu(22,99);
    h.ResolveGpu(h.NextId(),88);
    assert(h.Latest().gpu<0 && h.At(0).gpu<0);
    h.ResolveGpu(23,1.5);
    assert(h.At(0).gpu==1.5);
    h.Clear();
    h.Append({});
    h.ResolveGpu(23,17);
    assert(h.Latest().gpu<0 && h.Count()==1);
    std::cout<<"Frame timings, percentiles, delayed GPU, wrap, reset and CSV passed.\n";
}
