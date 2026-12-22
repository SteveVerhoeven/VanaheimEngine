#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <ostream>

namespace ScreenshotImage {
constexpr unsigned MaxSide = 4096;
struct Fit { unsigned x, y, width, height; };
inline bool SizeValid(unsigned w, unsigned h) { return w && h && w<=MaxSide && h<=MaxSide; }

// Fit the source without stretching it. Bars are black and opaque.
inline Fit Contain(unsigned sw, unsigned sh, unsigned w, unsigned h) {
    if(!sw || !sh || !SizeValid(w,h)) return {};
    if(std::uint64_t(sw)*h > std::uint64_t(sh)*w) {
        const auto scaled=static_cast<unsigned>(std::uint64_t(sh)*w/sw);
        const auto fitted=scaled?scaled:1;
        return {0,(h-fitted)/2,w,fitted};
    }
    const auto scaled=static_cast<unsigned>(std::uint64_t(sw)*h/sh);
    const auto fitted=scaled?scaled:1;
    return {(w-fitted)/2,0,fitted,h};
}

inline bool WriteBmp(std::ostream& out, const std::uint8_t* src, unsigned sw,
                     unsigned sh, std::size_t pitch, unsigned w, unsigned h) {
    const auto fit=Contain(sw,sh,w,h);
    if(!src || !fit.width || sw>16384 || sh>16384 || pitch<std::size_t(sw)*4 ||
       pitch>SIZE_MAX/sh) return false;
    std::array<std::uint8_t,54> header{};
    const auto u32=[&](unsigned at,std::uint32_t val){
        for(unsigned i=0;i<4;++i)header[at+i]=static_cast<std::uint8_t>(val>>(i*8));
    };
    header[0]='B'; header[1]='M';
    u32(2,54+w*h*4); u32(10,54); u32(14,40); u32(18,w);
    u32(22,std::uint32_t(0)-h); // Top-down BMP.
    header[26]=1; header[28]=32; u32(34,w*h*4);
    out.write(reinterpret_cast<const char*>(header.data()),header.size());
    std::array<std::uint8_t,MaxSide*4> row{};
    for(unsigned y=0;y<h && out;++y) {
        const bool content=y>=fit.y && y<fit.y+fit.height;
        const auto sourceY=content?((std::uint64_t(2)*(y-fit.y)+1)*sh)/(2*fit.height):0;
        const auto* in=src+sourceY*pitch;
        for(unsigned x=0;x<w;++x) {
            auto* p=row.data()+x*4;
            if(content && x>=fit.x && x<fit.x+fit.width) {
                const auto sourceX=((std::uint64_t(2)*(x-fit.x)+1)*sw)/(2*fit.width);
                const auto* q=in+sourceX*4;
                p[0]=q[2]; p[1]=q[1]; p[2]=q[0];
            }else p[0]=p[1]=p[2]=0;
            p[3]=255;
        }
        out.write(reinterpret_cast<const char*>(row.data()),w*4);
    }
    return out.good();
}
}
