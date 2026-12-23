#pragma once
#include "pcm.hpp"
#include "sds_receive.hpp"
#include <memory>
#include "../Source/NativeVoice.h"
namespace sy85 {
// Explicit sample audition, not a decoded SY85 voice. Owns PCM for engine lifetime.
class Audition {
 std::vector<int16_t> samples;
 PCM engine;
 double outputRate; float gain=1;
public:
 Audition(const sds::Receiver& r,double output,int root):samples(r.samples()),engine(samples,1e9/r.metadata().period,output,root),outputRate(output){}
 Audition(const Audition&)=delete; Audition& operator=(const Audition&)=delete;
 void apply(NativeVoice v){engine.setLowpass(nativeCutoff(v.cutoff,outputRate));gain=std::clamp(v.level,0,127)/127.f;}
 void on(int n,int v){engine.on(n,v);} void off(int n){engine.off(n);}
 void panic(){engine.panic();}
 float next(){return std::clamp(engine.next()*gain,-1.f,1.f);}
};
}
