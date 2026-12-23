#pragma once
#include "wave1.hpp"
#include <array>
#include <cmath>
#include <algorithm>
#include <optional>
namespace sy85 {
// Offline prototype: caller owns immutable sample for engine lifetime.
struct Loop { size_t begin,end; }; // half-open, software convention only
struct Envelope { double attack=0, decay=0, sustain=1, release=0; }; // seconds, generic linear ADSR
struct Filter { double cutoff=1000, q=0.7071067811865476; }; // generic low-pass, Hz and Q
class PCM {
 const std::vector<int16_t>& data; double rate,output; int root; std::optional<Loop> loop; Envelope env; double b0=1,b1=0,b2=0,a1=0,a2=0;
 struct Voice { bool active=false; int note=0; double pos=0,step=0,gain=0,level=0,releaseStep=0; int stage=0; double z1=0,z2=0; }; std::array<Voice,32> voices{};
public:
 PCM(const std::vector<int16_t>& d,double r,double o,int k,std::optional<Loop> l={},Envelope e={},std::optional<Filter> filter={}):data(d),rate(r),output(o),root(k),loop(l),env(e){
 if(!std::isfinite(e.attack)||!std::isfinite(e.decay)||!std::isfinite(e.sustain)||!std::isfinite(e.release)||e.attack<0||e.decay<0||e.release<0||e.sustain<0||e.sustain>1) throw std::invalid_argument("envelope");
 if(d.empty()||!std::isfinite(r)||!std::isfinite(o)||r<1||o<1||r>768000||o>768000||k<0||k>127) throw std::invalid_argument("sample settings");
 if(l&&(l->begin>=l->end||l->end>d.size())) throw std::invalid_argument("loop bounds");
 if(filter){auto f=*filter; if(!std::isfinite(f.cutoff)||!std::isfinite(f.q)||f.cutoff<=0||f.cutoff>=o*.49||f.q<.1||f.q>20) throw std::invalid_argument("filter settings");
 const double w=2*std::acos(-1.)*f.cutoff/o,c=std::cos(w),alpha=std::sin(w)/(2*f.q),a0=1+alpha;
 b0=(1-c)/(2*a0);b1=2*b0;b2=b0;a1=-2*c/a0;a2=(1-alpha)/a0;
 } }
 void setLowpass(double hz){
 if(!std::isfinite(hz)||hz<=0||hz>=output*.49)throw std::invalid_argument("cutoff");
 const double w=2*std::acos(-1.)*hz/output,c=std::cos(w),alpha=std::sin(w)/std::sqrt(2.),a0=1+alpha;
 b0=(1-c)/(2*a0);b1=2*b0;b2=b0;a1=-2*c/a0;a2=(1-alpha)/a0;
 }
 void on(int note,int velocity){if(note<0||note>127||velocity<0||velocity>127) throw std::invalid_argument("MIDI note"); if(!velocity){off(note);return;} auto it=std::find_if(voices.begin(),voices.end(),[](auto v){return !v.active;}); if(it==voices.end())it=voices.begin(); *it={true,note,0,rate/output*std::exp2((note-root)/12.0),velocity/127.0,env.attack==0?1.:0.,0,env.attack==0?1:0};}
 void panic(){for(auto& v:voices)v=Voice{};}
 void off(int note){for(auto& v:voices)if(v.active&&v.note==note&&v.stage!=3){if(env.release==0||v.level==0)v.active=false;else{v.stage=3;v.releaseStep=v.level/std::max(1.,env.release*output);}}}
 float next(){double sum=0;for(auto& v:voices){if(!v.active)continue; if(v.stage==0){v.level=std::min(1.,v.level+1./std::max(1.,env.attack*output));if(v.level>=1)v.stage=1;}else if(v.stage==1){v.level=env.decay==0?env.sustain:std::max(env.sustain,v.level-(1-env.sustain)/std::max(1.,env.decay*output));if(v.level<=env.sustain)v.stage=2;}else if(v.stage==3){v.level=std::max(0.,v.level-v.releaseStep);if(v.level<=0){v.active=false;continue;}} if(loop&&v.pos>=loop->end)v.pos=loop->begin+std::fmod(v.pos-loop->begin,double(loop->end-loop->begin)); if(v.pos>=data.size()){v.active=false;continue;} auto i=size_t(v.pos); auto j=std::min(i+1,data.size()-1);if(loop&&i+1==loop->end)j=loop->begin;double f=v.pos-i;double x=((1-f)*data[i]+f*data[j])/32768.; double y=b0*x+v.z1; v.z1=b1*x-a1*y+v.z2;v.z2=b2*x-a2*y;sum+=y*v.gain*v.level;v.pos+=v.step;}return float(sum);}
};
}
