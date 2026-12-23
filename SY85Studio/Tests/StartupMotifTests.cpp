#include "StartupMotif.h"
#include <cassert>
#include <fstream>
#include <iostream>
#include <iterator>
#include <vector>
using namespace sy85::startup;
using Bytes=std::vector<uint8_t>;
using Samples=std::vector<float>;
int main(int argc,char** argv){
 assert(argc==2);std::ifstream f(argv[1],std::ios::binary);
 Bytes asset{std::istreambuf_iterator<char>(f),{}};
 Clip clip;assert(clip.load(asset)&&clip.valid());
 assert(clip.sample(0,0)==0&&clip.sample(0,1)==0&&clip.sample(Clip::frames-1,0)==0&&clip.sample(Clip::frames-1,1)==0);
 assert(clip.sample(Clip::frames,0)==0&&clip.sample(0,-1)==0&&clip.sample(0,2)==0);
 bool positive=false,negative=false,stereo=false;
 float peak=0;double energy=0;
 for(size_t n=0;n<Clip::frames;++n){
  const auto l=clip.sample(n,0),r=clip.sample(n,1);
  peak=std::max({peak,std::abs(l),std::abs(r)});
  positive|=l>0;negative|=l<0;stereo|=l!=r;energy+=double(l)*l+double(r)*r;
 }
 assert(positive&&negative&&stereo&&peak>.15f&&peak<=.16f&&energy>1);
 for(auto pos:{0,4,8,12,16,20,22,24,28,32,34,36,40}){
  auto bad=asset;bad[size_t(pos)]^=1;
  assert(!clip.load(bad)&&!clip.valid());
 }
 assert(!clip.load({asset.data(),asset.size()-1}));assert(clip.load(asset));
 for(double rate:{8000.,44100.,48000.,96000.,192000.,384000.}){
  Player p;p.prepare(true,rate,asset);assert(p.playing());
  const size_t count=size_t(std::ceil(double(Clip::frames)*rate/Clip::rate))+64;
  Samples l(count),r(count);
  // Arbitrary callback boundaries, including the last partial block.
  size_t at=0;
  while(at<count){const auto n=std::min<size_t>(137,count-at);p.mix(l.data()+at,r.data()+at,int(n));at+=n;}
  assert(!p.playing());
  assert(*std::max_element(l.begin(),l.end())>.02f);
  for(size_t i=count-60;i<count;++i)assert(l[i]==0&&r[i]==0);
  p.release();p.prepare(true,rate,asset);assert(!p.playing());
  Samples original(64,.5f),other(64,-.5f);p.mix(original.data(),other.data(),64);
  for(size_t i=0;i<64;++i)assert(original[i]==.5f&&other[i]==-.5f);
 }
 // Exact asset playback at native rate and block independence.
 Player exact;exact.prepare(true,48000,asset);
 Samples l(Clip::frames),r(Clip::frames);exact.mix(l.data(),r.data(),int(l.size()));
 for(size_t i=0;i<l.size();++i)assert(l[i]==clip.sample(i,0)&&r[i]==clip.sample(i,1));
 Player mono;mono.prepare(true,48000,asset);
 Samples m(Clip::frames);mono.mix(m.data(),nullptr,int(m.size()));
 for(size_t i=0;i<m.size();++i)assert(m[i]==(l[i]+r[i])*.5f);
 // Existing full-scale or out-of-range host/hardware samples are unchanged.
 for(float baseline:{-1.1f,-1.f,-.99f,-.5f,0.f,.5f,.99f,1.f,1.1f}){
  for(float motif:{-.16f,0.f,.16f}){
   auto out=addQuiet(baseline,motif);
   if(std::abs(baseline)>=1.f||motif==0.f)assert(out==baseline);
   else assert(std::abs(out)<=1.f&&std::abs(out-baseline)<=.160001f);
  }
 }
 Player host;host.prepare(false,48000,asset);assert(!host.playing());
 Player disabled;disabled.cancel();disabled.prepare(true,48000,asset);assert(!disabled.playing());
 Player invalid;invalid.prepare(true,0,asset);assert(!invalid.playing());
 invalid.prepare(true,48000,{});assert(!invalid.playing());
 Player expired(Player::Clock::now()-std::chrono::seconds(11));expired.prepare(true,48000,asset);assert(!expired.playing());
 Player noOutput;noOutput.prepare(true,48000,asset);noOutput.mix(nullptr,nullptr,1024);noOutput.release();noOutput.prepare(true,48000,asset);assert(noOutput.playing());
 Player interrupted;interrupted.prepare(true,48000,asset);
 Samples a(4800),b(4800);interrupted.mix(a.data(),b.data(),4800);interrupted.release();interrupted.prepare(true,44100,asset);assert(!interrupted.playing());
 Player stop;stop.prepare(true,48000,asset);stop.mix(a.data(),b.data(),4800);stop.cancel();
 a.assign(4800,0);b.assign(4800,0);stop.mix(a.data(),b.data(),4800);
 assert(!stop.playing());for(size_t i=580;i<a.size();++i)assert(a[i]==0&&b[i]==0);
 stop.prepare(true,48000,asset);assert(!stop.playing());
 Player cancelBefore;cancelBefore.prepare(true,48000,asset);cancelBefore.cancel();
 a.assign(4800,.3f);cancelBefore.mix(a.data(),nullptr,4800);assert(!cancelBefore.playing());
 for(auto x:a)assert(x==.3f);
 std::cout<<"Original PCM format, peak, stereo/mono, rate adaptation, bounded one-shot, cancellation and headroom passed\n";
}
