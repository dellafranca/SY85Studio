#pragma once
#include <algorithm>
#include <atomic>
#include <cmath>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <span>
namespace sy85::startup {
// Our own canonical 44-byte stereo PCM WAV only; no arbitrary file loading.
class Clip {
 std::span<const uint8_t> bytes{};
 static uint32_t le(std::span<const uint8_t> b,size_t offset,int n) noexcept {
  uint32_t value=0;
  for(int i=0;i<n;++i)value|=uint32_t(b[offset+size_t(i)])<<(8*i);
  return value;
 }
 static bool tag(std::span<const uint8_t> b,size_t i,const char* s) noexcept{
  return b[i]==s[0]&&b[i+1]==s[1]&&b[i+2]==s[2]&&b[i+3]==s[3];
 }
public:
 static constexpr uint32_t rate=48000,frames=74400;
 bool load(std::span<const uint8_t> data) noexcept {
  bytes={};
  if(data.size()!=44+frames*4||!tag(data,0,"RIFF")||!tag(data,8,"WAVE")||
     !tag(data,12,"fmt ")||!tag(data,36,"data")||
     le(data,4,4)!=data.size()-8||le(data,16,4)!=16||
     le(data,20,2)!=1||le(data,22,2)!=2||le(data,24,4)!=rate||
     le(data,28,4)!=rate*4||le(data,32,2)!=4||le(data,34,2)!=16||
     le(data,40,4)!=frames*4)return false;
  bytes=data.subspan(44);return true;
 }
 bool valid()const noexcept{return !bytes.empty();}
 float sample(size_t frame,int channel)const noexcept{
  if(!valid()||frame>=frames||channel<0||channel>1)return 0;
  const auto u=le(bytes,frame*4+size_t(channel)*2,2);
  return float(u>=32768?int(u)-65536:int(u))/32768.0f;
 }
};
// Add only to available headroom; never attenuate or clip the hardware return.
inline float addQuiet(float input,float motif) noexcept{
 if(!std::isfinite(input)||std::abs(input)>=1.0f)return input;
 return input+std::clamp(motif,-.16f,.16f)*(1.0f-std::abs(input));
}
// Audio lifecycle methods and mix are called on JUCE's serialized playback
// lifecycle/audio callback. UI only sets the lock-free cancellation flag.
// One shot per standalone processor, even if its editor/device is recreated.
class Player {
public:
 using Clock=std::chrono::steady_clock;
private:
 const Clock::time_point launch;
 bool expired()const noexcept{return Clock::now()-launch>std::chrono::seconds(10);}
 Clip clip;
 std::atomic<bool> cancelled{false};
 bool consumed=false,ready=false,started=false;
 double cursor=0,step=1;
 float fade=1,fadeStep=.001f;
public:
 explicit Player(Clock::time_point opened=Clock::now())noexcept:launch(opened){}
 void cancel()noexcept{cancelled.store(true,std::memory_order_relaxed);}
 void release()noexcept{ready=false;started=false;}
 void prepare(bool standalone,double deviceRate,std::span<const uint8_t> data)noexcept{
  release();
  if(!standalone||consumed||expired()||cancelled.load(std::memory_order_relaxed)
     ||!std::isfinite(deviceRate)||deviceRate<8000||deviceRate>384000||!clip.load(data))return;
  cursor=0;step=double(Clip::rate)/deviceRate;fade=1;
  fadeStep=float(1.0/(.012*deviceRate));ready=true;
 }
 void mix(float* left,float* right,int n)noexcept{
  if(!ready||!left||n<=0)return;
  if(!started&&(expired()||cancelled.load(std::memory_order_relaxed))){ready=false;consumed=true;return;}
  started=true;consumed=true;
  const bool stop=cancelled.load(std::memory_order_relaxed);
  for(int i=0;i<n;++i){
   if(cursor>=Clip::frames||fade<=0){ready=false;return;}
   const auto frame=size_t(cursor);const float frac=float(cursor-double(frame));
   auto interp=[&](int c){const float a=clip.sample(frame,c);return a+(clip.sample(frame+1,c)-a)*frac;};
   const float l=interp(0)*fade,r=interp(1)*fade;
   if(right){left[i]=addQuiet(left[i],l);right[i]=addQuiet(right[i],r);}
   else left[i]=addQuiet(left[i],(l+r)*.5f);
   cursor+=step;
   if(stop)fade=std::max(0.0f,fade-fadeStep);
  }
  if(cursor>=Clip::frames||fade<=0)ready=false;
 }
 bool playing()const noexcept{return ready;}
};
}
