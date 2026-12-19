#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

// Original mono PCM for Signal 07. Generate once, share immutable samples
// across Play sessions. The output device handles resampling and looping.
namespace StationSounds {
enum Cue { Cable, Heater, Wind, Score, WestFuse, EastFuse, Gate, Count };
constexpr int Rate=24000;
inline bool Loops(Cue cue){return cue<WestFuse;}
inline std::vector<std::int16_t> Render(Cue cue){
    constexpr double tau=6.283185307179586;
    const int frames=cue==Score?Rate*12:Loops(cue)?Rate*4:cue==Gate?Rate:Rate/2;
    std::vector<std::int16_t> samples(frames);
    std::uint32_t seed=4187;
    double low=0,slow=0;
    for(int i=0;i<frames;++i){
        const double t=double(i)/Rate;
        const auto tone=[t](double hz){return std::sin(6.283185307179586*t*hz);};
        seed=1664525u*seed+1013904223u;
        const double noise=double(seed>>16)/32768.-1.;
        low+=.09*(noise-low);
        slow+=.018*(noise-slow);
        double value=0;
        switch(cue){
        case Cable:{
            const double arc=.5+.5*tone(3.25)*tone(8);
            value=.23*tone(100)+arc*(.26*tone(300)+.46*noise);
            break;
        }
        case Heater:
            value=.32*tone(87)+.18*tone(174)+.46*low;
            break;
        case Wind:
            value=(low+2.6*slow)*(.53+.19*tone(.25)+.12*tone(.75));
            break;
        case Score:{
            constexpr double melody[]={293.66,349.23,440.,329.63};
            const double beat=std::fmod(t,3.);
            const double swell=std::sin(tau*beat/6.);
            value=.22*tone(110)+.18*tone(146.83)+.12*tone(220.25)
                +.32*swell*swell*tone(melody[i/(3*Rate)]);
            break;
        }
        case WestFuse: case EastFuse:
            value=.68*tone(cue==WestFuse?659.:880.)*std::exp(-8*t);
            if(t>.1)value+=.48*std::sin(tau*(t-.1)*(cue==WestFuse?988.:1318.))*std::exp(-9*(t-.1));
            break;
        case Gate:
            value=(.37*std::sin(tau*(110*t-27*t*t))+.55*low)*std::sin(.5*tau*t)
                +.64*noise*std::exp(-32*t);
            break;
        default: break;
        }
        // Short attack and release avoid discontinuities at the buffer seam.
        const double edge=(std::min)(1.,(std::min)(i,frames-1-i)/(Loops(cue)?960.:96.));
        samples[i]=static_cast<std::int16_t>(32767.*edge*std::clamp(value,-1.,1.));
    }
    return samples;
}
inline const std::vector<std::int16_t>& Samples(Cue cue){
    struct Bank {
        std::vector<std::int16_t> clips[Count];
        Bank(){for(int i=0;i<Count;++i)clips[i]=Render(static_cast<Cue>(i));}
    };
    static const Bank bank;
    return bank.clips[cue];
}
}
