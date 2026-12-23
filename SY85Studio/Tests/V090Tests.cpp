#include "EffectsWire.h"
#include "Monitor.h"
#include "FxCaptureState.h"
#include "PickerIntent.h"
#include "BridgeSafety.h"
#include <cassert>
#include <fstream>
#include <iterator>
#include <iostream>
using namespace sy85;
int main(int argc,char** argv){
 assert(argc==2);
 std::ifstream f(argv[1],std::ios::binary);pf::Bytes voice((std::istreambuf_iterator<char>(f)),{});
 assert(fx::valid(voice));
 assert(fx::formatted(fx::Format::lpf,20)=="10 kHz");
 assert(fx::formatted(fx::Format::lpf,19)=="9 kHz");
 assert(fx::formatted(fx::Format::lpf,14)=="5.0 kHz");
 assert(fx::formatted(fx::Format::lpf,13)=="4.5 kHz");
 assert(fx::formatted(fx::Format::lpf,25)=="Thru");
 assert(fx::formatted(fx::Format::gain,6)=="0 dB"&&fx::formatted(fx::Format::gain,5)=="-2 dB");
 assert(fx::formatted(fx::Format::gain,12)=="+12 dB"&&fx::formatted(fx::Format::gain,0)=="-12 dB");
 assert(fx::formatted(fx::Format::high,8)=="0.9"&&fx::formatted(fx::Format::high,7)=="0.8");
 assert(fx::formatted(fx::Format::milliseconds,40)=="40 ms");
 assert(fx::formatted(fx::Format::percent,23)=="23 %");
 assert(!fx::candidate(1,0)&&!fx::candidate(38,0)&&!fx::candidate(38,3));
 assert(fx::candidate(38,5)->maximum==127);
 for(int unit=0;unit<2;++unit)for(auto c:fx::candidates){
  auto b=voice;b[34+unit]=uint8_t(c.algorithm);
  int offset=42+26*unit+c.relative;
  for(int i=0;i<c.width;++i)b[offset-i]=0;
  pf::checksum(b);
  for(int v=0;v<=c.maximum;++v){
   auto next=fx::stage(b,unit,c.parameter,v);
   assert(next&&fx::value(*next,unit,c.parameter)==v);
   if(v)assert(fx::candidateEdit(b,*next));
   for(size_t i=0;i<b.size();++i)if(i!=size_t(offset)&&i!=b.size()-2)assert(b[i]==(*next)[i]);
  }
  b[offset-1]=1;pf::checksum(b);assert(!fx::value(b,unit,c.parameter)&&!fx::stage(b,unit,c.parameter,0));
 }
 auto hp=voice;hp[35]=38;for(int i=68;i<92;++i)hp[i]=0;
 hp[71]=8;hp[83]=9;pf::checksum(hp);
 assert(fx::readOnlyText(hp,1,0)=="3.2 kHz (read only)"&&fx::readOnlyText(hp,1,3)=="1.2 s (read only)");
 assert(!fx::stage(hp,1,0,7)&&!fx::stage(hp,1,3,8));
 // Valid captured-shape Performance. Distinct stored levels, including disabled layer D.
 pf::Bytes base(pf::wireSize,0);base[0]=240;base[1]=67;base[3]=122;base[4]=2;base[5]=26;base.back()=247;
 const std::string id="LM  0065PF";std::copy(id.begin(),id.end(),base.begin()+6);base[30]=127;base[33]=2;base[34]=1;base[35]=38;
 for(int l=0;l<4;++l){auto at=pf::layerOffset(l);base[at+2]=l<3; base[at+4]=uint8_t(90+l*9);base[at+6]=64;base[at+7]=32;base[at+13]=127;base[at+14]=1;base[at+15]=127;}
 pf::checksum(base);assert(pf::capture(base)&&pf::layout(base));
 Monitor m;m.toggle(0,1);m.toggle(2,0);
 auto masked=monitoredPerformance(base,m);
 // Disabled layers may not be masked by individual volume writes.
 masked[pf::layerOffset(3)+4]=base[pf::layerOffset(3)+4];
 masked[33]=0;masked[45]=22;pf::checksum(masked);
 auto merged=mergeMonitoredFxReadback(base,m,masked,1,0);
 assert(merged&&(*merged)[33]==0&&(*merged)[45]==22);
 for(int l=0;l<4;++l)assert(pf::value(*merged,l,pf::Field::volume)==pf::value(base,l,pf::Field::volume));
 auto bad=masked;bad[pf::layerOffset(1)+4]=6;pf::checksum(bad);assert(!mergeMonitoredFxReadback(base,m,bad,1,0));
 bad=masked;bad[pf::layerOffset(0)+4]=95;pf::checksum(bad);assert(!mergeMonitoredFxReadback(base,m,bad,1,0));
 bad=masked;bad[105]=64;pf::checksum(bad);assert(!mergeMonitoredFxReadback(base,m,bad,1,0));
 bad=masked;bad[35]=5;pf::checksum(bad);assert(!mergeMonitoredFxReadback(base,m,bad,1,0));
 assert(!mergeMonitoredFxReadback(base,m,masked,1,1));
 bad=masked;bad[30]=0;pf::checksum(bad);assert(!mergeMonitoredFxReadback(base,m,bad,1,0));
 bad=masked;bad[33]=2;bad[34]=53;pf::checksum(bad);
 assert(mergeMonitoredFxReadback(base,m,bad,2,53));
 bad.back()=0;assert(!mergeMonitoredFxReadback(base,m,bad,2,53));
 assert(!mergeMonitoredFxReadback(base,{},masked,1,0));
 // All mask combinations and both type selector targets.
 for(unsigned mute=0;mute<16;++mute)for(unsigned solo=0;solo<16;++solo){
  Monitor overlay{mute,solo};if(!overlay.active())continue;
  for(int p=1;p<=3;++p){int target=p==1?1:2;auto r=monitoredPerformance(base,overlay);r[32+p]=uint8_t(target);pf::checksum(r);
   auto a=mergeMonitoredFxReadback(base,overlay,r,p,target);assert(a);
   for(int l=0;l<4;++l)assert(pf::value(*a,l,pf::Field::volume)==pf::value(base,l,pf::Field::volume));
  }
 }
 fx::CaptureState c;assert(!c.canCopy(false));c.mark();c.begin();assert(c.pending&&!c.canCopy(false));
 c.changed();c.finish(true);assert(c.canCopy(false)&&!c.canCopy(true));c.mark();assert(!c.canCopy(false));
 c.begin();c.finish(false);assert(c.failed&&!c.canCopy(false));c.begin();c.invalidate();c.finish(true);assert(!c.canCopy(false));c.begin();c.finish(true);c.changed();assert(!c.canCopy(false));
 ui::PickerIntent i;i.queue(0,4,true,100);assert(!i.take(449));
 i.queue(1,5,true,300);assert(!i.take(600));auto selection=i.take(650);assert(selection&&selection->bank==1&&selection->slot==5&&selection->preview&&!i.take(651));
 i.queue(0,12,true,800);i.queue(3,22,false,900);assert(!i.take(1249));auto commit=i.take(1250);assert(commit&&!commit->preview&&commit->slot==22);
 i.queue(2,2,true,1300);i.cancel();assert(!i.take(9999));
 std::cout<<"v0.90 FX lookup and protected staging, masked topology readback, capture and picker state passed\n";
}
