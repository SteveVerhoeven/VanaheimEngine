#include "../VanaheimEngine/CinematicAvi.h"
#include <cassert>
#include <sstream>
int main(){
    using namespace CinematicAvi;
    Timeline timeline;
    assert(timeline.Record(Frame(FrameBytes,2),0));
    assert(!timeline.NeedsFrame(99));
    assert(timeline.Record(Frame(FrameBytes,90),270));
    assert(timeline.slots==std::vector<unsigned>({0,0,1}));
    timeline.Finish(470);
    assert(timeline.slots==std::vector<unsigned>({0,0,1,1}));
    std::ostringstream result;
    assert(Write(result,timeline.samples,timeline.slots));
    const auto bytes=result.str();
    auto read=[&](unsigned p){std::uint32_t n=0;for(unsigned i=0;i<4;i++)n|=std::uint32_t(static_cast<unsigned char>(bytes.at(p+i)))<<(8*i);return n;};
    assert(bytes.substr(0,4)=="RIFF" && read(4)==bytes.size()-8);
    assert(bytes.substr(220,4)=="movi" && bytes.substr(224,4)=="00db");
    assert(read(228)==FrameBytes && bytes.at(232)==2);
    const auto index=224+4*(8+FrameBytes);
    assert(bytes.substr(index,4)=="idx1" && read(index+16)==4);
    std::ostringstream invalid;
    assert(!Write(invalid,timeline.samples,{9}) && invalid.str().empty());
}
