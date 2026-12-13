#pragma once
#include "core.hpp"

namespace radio {
// One worker fills this FIFO. Only the device callback moves its read cursor.
// The callback performs no allocation, file I/O or locking.
struct Mixer {
    static constexpr unsigned cap=131072, mask=cap-1;
    std::array<float,cap*2> pcm{};
    std::atomic<unsigned> read{0},write{0};
    std::atomic<bool> fading{false}, silent{true};
    std::atomic<ULONGLONG> lastRender{0};
    Control* ctrl{};
    int channel=-1;
    bool primed=false;
    unsigned ramp=0;
    float gain=0,delta=0,goal=0;

    void reset(Control& c,int s){
        ctrl=&c;channel=s;read=0;write=0;fading=false;primed=false;silent=true;
        ramp=0;gain=delta=goal=0;lastRender=GetTickCount64();
    }
    void render(float* out,unsigned frames){
        lastRender=GetTickCount64();
        unsigned start=read.load(std::memory_order_relaxed);
        unsigned avail=write.load(std::memory_order_acquire)-start;
        bool active=!fading && ctrl->desired()==channel;
        unsigned buffer=channel==local?rate/6:rate;
        if(!primed&&avail>=buffer)primed=true;
        float request=active&&primed ? ctrl->volume.load()*0.01f : 0;
        if(request!=goal){
            goal=request;
            ramp=unsigned((active?(gain==0?0.35:0.07):0.16)*rate);
            delta=(goal-gain)/ramp;
        }
        unsigned used=0;
        for(unsigned i=0;i<frames;++i){
            if(ramp){gain+=delta;if(!--ramp)gain=goal;}
            if((active||gain>0)&&primed&&used<avail){
                unsigned j=2*((start+used++)&mask);
                for(unsigned side=0;side<2;++side){
                    float x=pcm[j+side]*gain;
                    out[i*2+side]=std::isfinite(x)?std::clamp(x,-1.f,1.f):0.f;
                }
            }else out[i*2]=out[i*2+1]=0;
        }
        if(used==avail){primed=false;gain=goal=0;ramp=0;}
        read.store(start+used,std::memory_order_release);
        silent=(gain==0);
    }
};
}
