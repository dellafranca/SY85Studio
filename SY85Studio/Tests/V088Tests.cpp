#include "Monitor.h"
#include "BridgeSafety.h"
#include "KeyMonitorPacket.h"
#include "SongNavigation.h"
#include <cassert>
#include <iostream>
using namespace sy85;
static pf::Bytes perf(){
 pf::Bytes b(pf::wireSize,0);b[0]=240;b[1]=67;b[3]=122;b[4]=2;b[5]=26;b.back()=247;
 const std::string id="LM  0065PF";std::copy(id.begin(),id.end(),b.begin()+6);
 b[30]=127;b[33]=2;b[34]=50;b[35]=64;b[115]=100;
 for(int l=0;l<4;++l){auto i=pf::layerOffset(l);b[i+1]=uint8_t(l|0x10);b[i+2]=1;b[i+3]=uint8_t(l+2);b[i+4]=uint8_t(90+l);b[i+5]=0x32;b[i+6]=64;b[i+7]=32;b[i+9]=90;b[i+13]=127;b[i+14]=1;b[i+15]=127;b[i+36]=12;}
 pf::checksum(b);return b;
}
static multi::Bytes song(int num){
 multi::Bytes b(multi::wireSize,0);b[0]=240;b[1]=67;b[3]=122;b[4]=(multi::wireSize-8)/128;b[5]=(multi::wireSize-8)%128;b.back()=247;b[31]=uint8_t(num);
 const std::string id="LM  0065MU", name="SYnergy ";std::copy(id.begin(),id.end(),b.begin()+6);std::copy(name.begin(),name.end(),b.begin()+multi::nameOffset);
 for(int p=0;p<16;++p){multi::put(b,p,0,p%4);multi::put(b,p,1,0xc0|p);multi::put(b,p,2,100);multi::put(b,p,3,64);multi::put(b,p,4,64);multi::put(b,p,5,32);}
 multi::checksum(b);return b;
}
int main(){
 using F=pf::Field;
 auto raw=perf();assert(pf::layout(raw));
 for(int l=0;l<4;++l){
  assert(pf::factoryReferenceBank(raw,l));
  auto candidate=candidateVoice(raw,l,3,60);
  assert(pf::layout(candidate)&&pf::internalBank(candidate,l)&&pf::value(candidate,l,F::program)==60);
  assert(pf::aliasAssignmentEdit(raw,candidate)&&performanceReferenceChanged(raw,candidate));
  assert(pf::value(raw,l,F::program)==l+2); // preview never changes logical original
  Monitor m;m.toggle(l,0);
  auto masked=monitoredPerformance(candidate,m);
  assert(pf::value(masked,l,F::volume)==0&&pf::value(candidate,l,F::volume)==90+l);
  auto audition=monitoredPerformance(candidate,m,l);
  assert(pf::value(audition,l,F::volume)==90+l);
  for(int other=0;other<4;++other)if(other!=l)assert(pf::value(audition,other,F::volume)==0);
  auto restore=monitoredPerformance(raw,m);
  assert(pf::factoryReferenceBank(restore,l)&&pf::value(restore,l,F::program)==l+2&&pf::value(restore,l,F::volume)==0);
  for(const auto& b:{masked,audition,restore})assert(allowedBridgeTx(pf::editBuffer(b)));
  assert(monitoredPerformance(raw,{})==raw&&m.silent(l));
  assert(!performanceReferenceChanged(raw,pf::change(raw,l,F::volume,50)));
  assert(candidateVoice(pf::change(raw,l,F::enabled,0),l,0,2).empty());
 }
 assert(monitoredPerformance({},{}).empty());
 for(int n=0;n<10;++n){
  auto saved=song(n),actual=saved;assert(multi::valid(saved)&&multi::sameSongName(saved,actual));
  multi::Live stream;assert(stream.arm(actual)&&stream.settled(saved));
  auto newVol=saved;newVol.at(multi::offset(1,2))=77;multi::checksum(newVol);
  assert(multi::sameSongName(saved,newVol)&&!stream.settled(newVol));
  assert(!multi::sameSongName(saved,song((n+1)%10)));
  actual[multi::nameOffset]='X';multi::checksum(actual);assert(!multi::sameSongName(saved,actual));
  // Readback, not a Song bulk write.
  assert(!allowedBridgeTx(saved)&&allowedBridgeTx(multi::request(n)));
 }
 // Key monitor packets travel only from bridge to UI. Full snapshot covers all
 // 128 note positions, including a zero snapshot for release/lost connection.
 for(int n=0;n<128;++n){KeyMonitorSnapshot k;k.keys[n]=true;k.event=0x34560080u|uint32_t(n);
  auto wire=keyMonitorPacket(k);auto result=parseKeyMonitorPacket(wire);
  assert(result&&result->keys==k.keys&&result->event==k.event&&!allowedBridgeTx(wire));
  assert(!parseKeyMonitorPacket(std::span(wire).first(24)));wire[4]='N';assert(!parseKeyMonitorPacket(wire));
 }
 assert(keyMonitorFresh(100,450)&&!keyMonitorFresh(100,451)&&!keyMonitorFresh(0,1)&&!keyMonitorFresh(100,99));
 std::cout<<"v0.88 reversible alias preview, monitor overlay, safe Multi comparison and passive key telemetry passed\n";
}
