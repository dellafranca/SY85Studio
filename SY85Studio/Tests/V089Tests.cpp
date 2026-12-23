#include "EffectsWire.h"
#include "BridgeSafety.h"
#include "HostKeyMonitor.h"
#include <cassert>
#include <fstream>
#include <iterator>
#include <iostream>
using namespace sy85;
int main(int argc,char** argv){
 assert(argc==2);
 std::ifstream f(argv[1],std::ios::binary);pf::Bytes raw((std::istreambuf_iterator<char>(f)),{});
 assert(fx::valid(raw));
 for(int d=0;d<16;++d)for(bool performance:{false,true})for(int v=0;v<3;++v){
  auto b=fx::routingPacket(performance,v,d);
  assert(fx::isRoutingPacket(b,d)&&allowedBridgeTx(b));
  b[9]=3;assert(!fx::isRoutingPacket(b,d)&&!allowedBridgeTx(b));b[9]=1;
  b[5]=127;assert(!allowedBridgeTx(b));b[5]=0;b[8]=1;assert(!allowedBridgeTx(b));
 }
 assert(fx::routingPacket(false,3).empty());
 assert(fx::routingPacket(true,0,16).empty());
 for(int group=0;group<3;++group)for(int u=0;u<2;++u)for(int p=0;p<8;++p){
  pf::Bytes m{240,67,16,41,uint8_t(group),0,0,uint8_t(10+10*u+p),64,2,247};
  auto o=fx::observe(m);assert(o&&o->group==group&&o->unit==u&&o->parameter==p&&o->rawValue==8194);
  assert(!allowedBridgeTx(m));m[5]=1;assert(!fx::observe(m));
 }
 auto changed=raw;changed[33]=uint8_t((raw[33]+1)%3);pf::checksum(changed);
 auto report=fx::captureReport(changed,raw);
 assert(report.find("Byte 33:")!=std::string::npos&&report.find("1 changed byte(s)")!=std::string::npos);
 changed[70]^=1;pf::checksum(changed);assert(fx::captureReport(changed,raw).find("2 changed byte(s)")!=std::string::npos);
 assert(fx::captureReport(raw,raw).find("0 changed byte(s)")!=std::string::npos);
 assert(fx::captureReport({}).find("No validated")!=std::string::npos);
 std::array<uint8_t,hostKeyPacketSize> osc{};
 std::copy(hostKeyAddress.begin(),hostKeyAddress.end(),osc.begin());
 osc[12]=',';for(int i=13;i<30;++i)osc[i]='i';
 auto put=[&](size_t j,uint32_t v){for(int i=0;i<4;++i)osc[32+4*j+i]=uint8_t(v>>(24-8*i));};
 for(int k=0;k<128;++k){
  for(int j=0;j<16;++j)put(j,j==k/8?1u<<(k%8):0);
  put(16,uint32_t(256+128+k));
  auto key=parseHostKeys(osc);assert(key&&key->keys[k]&&key->event==uint32_t(384+k));
  for(int j=0;j<128;++j)assert(key->keys[j]==(j==k));
  assert(!allowedBridgeTx(osc)&&!allowedBridgeTx(keyMonitorPacket(*key)));
 }
 auto bad=osc;bad[0]='X';assert(!parseHostKeys(bad));bad=osc;bad[13]='f';assert(!parseHostKeys(bad));bad=osc;bad[34]=1;assert(!parseHostKeys(bad));
 put(16,7);assert(!parseHostKeys(osc));put(16,0);assert(parseHostKeys(osc));
 assert(!parseHostKeys(std::span(osc).first(osc.size()-1)));
 std::cout<<"v0.89 routing commands, capture differences and isolated OSC monitor passed\n";
}
