#pragma once
#include "SpatialAudio.h"
#include "StationSounds.h"
#include "Scene.h"
#include "ScenePhysics.h"
#include <xaudio2.h>
#pragma comment(lib,"xaudio2.lib")
#pragma comment(lib,"ole32.lib")

// Voices own no scene pointers. The source buffers live in StationSounds
// for the lifetime of the process. Use a stereo bus even on surround devices.
class StationAudio final {
    using Cue=StationSounds::Cue;
    struct Voice {
        IXAudio2SourceVoice* output=nullptr;
        Physics::Id body=0;
        SpatialAudio::Source source;
        SpatialAudio::Stereo dry,gains;
        unsigned triggers=0;
    };
    Voice voices[StationSounds::Count];
    SpatialAudio::Listener lastListener{};
    bool hasListener=false;
    IXAudio2* engine=nullptr;
    IXAudio2MasteringVoice* master=nullptr;
    IXAudio2SubmixVoice* stereo=nullptr;
    bool initializedCOM=false,station=false,suspended=false;

    void Close(){
        if(engine)engine->StopEngine();
        for(auto& v:voices){
            if(v.output)v.output->DestroyVoice();
            v.output=nullptr;
        }
        if(stereo)stereo->DestroyVoice();
        if(master)master->DestroyVoice();
        if(engine)engine->Release();
        stereo=nullptr;
        master=nullptr;
        engine=nullptr;
        if(initializedCOM)CoUninitialize();
        initializedCOM=false;
    }
    bool Submit(Cue cue){
        const auto& pcm=StationSounds::Samples(cue);
        XAUDIO2_BUFFER buffer{};
        buffer.pAudioData=reinterpret_cast<const BYTE*>(pcm.data());
        buffer.AudioBytes=static_cast<UINT32>(pcm.size()*sizeof(pcm.front()));
        buffer.LoopCount=StationSounds::Loops(cue)?XAUDIO2_LOOP_INFINITE:0;
        buffer.Flags=XAUDIO2_END_OF_STREAM;
        return SUCCEEDED(voices[cue].output->SubmitSourceBuffer(&buffer));
    }
    void ApplyMix(Cue cue){
        auto& v=voices[cue];
        const float group=cue==StationSounds::Wind?ambience:cue==StationSounds::Score?music:effects;
        v.gains=SpatialAudio::Mix(v.dry,group,muted);
        if(!engine)return;
        const float matrix[]={v.gains.left,v.gains.right};
        if(FAILED(v.output->SetOutputMatrix(stereo,1,2,matrix)) ||
           FAILED(v.output->SetVolume(1.f)))Close();
    }
    bool Open(){
        const auto hr=CoInitializeEx(nullptr,COINIT_MULTITHREADED);
        initializedCOM=SUCCEEDED(hr);
        if(!initializedCOM && hr!=RPC_E_CHANGED_MODE)return false;
        if(FAILED(XAudio2Create(&engine)) || FAILED(engine->CreateMasteringVoice(&master)))return false;
        XAUDIO2_VOICE_DETAILS details{};
        master->GetVoiceDetails(&details);
        if(FAILED(engine->CreateSubmixVoice(&stereo,2,details.InputSampleRate)))return false;
        XAUDIO2_SEND_DESCRIPTOR destination{0,stereo};
        XAUDIO2_VOICE_SENDS sends{1,&destination};
        WAVEFORMATEX format{};
        format.wFormatTag=WAVE_FORMAT_PCM;
        format.nChannels=1;
        format.nSamplesPerSec=StationSounds::Rate;
        format.wBitsPerSample=16;
        format.nBlockAlign=2;
        format.nAvgBytesPerSec=2*StationSounds::Rate;
        for(int i=0;i<StationSounds::Count;++i){
            auto& out=voices[i].output;
            if(FAILED(engine->CreateSourceVoice(&out,&format,0,XAUDIO2_DEFAULT_FREQ_RATIO,nullptr,&sends))
                || FAILED(out->SetVolume(0.f)))return false;
            const auto cue=static_cast<Cue>(i);
            if(StationSounds::Loops(cue) && !Submit(cue))return false;
            if(FAILED(out->Start()))return false;
        }
        return true;
    }
public:
    float effects=.8f,ambience=.65f,music=.4f;
    bool muted=false;
    StationAudio()=default;
    StationAudio(const StationAudio&)=delete;
    StationAudio& operator=(const StationAudio&)=delete;
    ~StationAudio(){Close();}
    bool HasListener() const {return hasListener;}
    SpatialAudio::Listener LastListener() const {return lastListener;}
    const SpatialAudio::Source& SourceFor(Cue cue) const {return voices[cue].source;}
    bool Enabled() const {return station;}
    bool Available() const {return engine!=nullptr;}
    bool Suspended() const {return suspended;}
    SpatialAudio::Stereo Gains(Cue cue) const {return voices[cue].gains;}
    unsigned Triggers(Cue cue) const {return voices[cue].triggers;}

    void Attach(Scene& scene,const Physics::World& simulation){
        using namespace StationSounds;
        const auto bind=[&](Cue cue,const char* name,float radius,float level){
            auto* obj=scene.GetObjectByName(name);
            if(!obj || !simulation.GetSettings(obj->ObjectId()))return false;
            auto& v=voices[cue];
            v.body=obj->ObjectId();
            const auto p=simulation.GetPose(v.body).position;
            v.source={{p.x,p.y,p.z},radius,level};
            return true;
        };
        if(!bind(Cable,"Faulted cable",13,.24f) || !bind(Heater,"Heater",14,.32f)
            || !bind(Gate,"Track gate",18,.48f) || !bind(WestFuse,"West fuse",10,.38f)
            || !bind(EastFuse,"East fuse",10,.38f))return;
        station=true;
        const bool offline=GetEnvironmentVariableA("VANAHEIM_SMOKE",nullptr,0)!=0;
        if(!offline && !Open())Close();
    }
    void Suspend(bool value){
        suspended=value;
        if(value){
            if(engine)engine->StopEngine();
            return;
        }
        // Commit edits from the pause menu before restarting the device.
        for(int i=0;i<StationSounds::Count;++i)ApplyMix(static_cast<Cue>(i));
        if(engine && FAILED(engine->StartEngine()))Close();
    }
    void Update(SpatialAudio::Listener ear,const Physics::World& simulation,
                const Gameplay::Interactions& actions){
        using namespace StationSounds;
        if(!station)return;
        lastListener=ear;
        hasListener=true;
        for(int i=0;i<Count;++i){
            const auto cue=static_cast<Cue>(i);
            auto& v=voices[i];
            // Retain a pickup's last position after physics removes its body.
            if(v.body && simulation.GetSettings(v.body)){
                const auto p=simulation.GetPose(v.body).position;
                v.source.position={p.x,p.y,p.z};
            }
            const bool trigger=!Loops(cue) && std::find(actions.changed.begin(),
                actions.changed.end(),v.body)!=actions.changed.end();
            if(trigger)++v.triggers;
            v.dry=v.body?SpatialAudio::Pan(ear,v.source):
                cue==Wind?SpatialAudio::Stereo{.13f,.13f}:SpatialAudio::Stereo{.085f,.085f};
            ApplyMix(cue);
            if(engine && trigger && !Submit(cue))Close();
        }
    }
};
