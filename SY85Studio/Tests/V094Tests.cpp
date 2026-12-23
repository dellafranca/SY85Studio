#include "ProjectRecall.h"
#include "BridgeSafety.h"
#include "Multi.h"
#include <cassert>
#include <fstream>
#include <iterator>
#include <iostream>
using namespace sy85;
using B=pf::Bytes;
static B performance(){
 B b(pf::wireSize);b[0]=0xf0;b[1]=0x43;b[3]=0x7a;b[4]=(b.size()-8)/128;b[5]=(b.size()-8)%128;
 std::string id="LM  0065PF";std::copy(id.begin(),id.end(),b.begin()+6);b[30]=127;b.back()=0xf7;
 for(int p=0;p<4;++p){auto i=pf::layerOffset(p);b[i+6]=1;b[i+7]=1;b[i+14]=1;b[i+15]=127;}
 pf::checksum(b);assert(pf::layout(b));return b;
}
static B mixer(){
 B b(multi::wireSize);b[0]=0xf0;b[1]=0x43;b[3]=0x7a;b[4]=(b.size()-8)/128;b[5]=(b.size()-8)%128;
 std::string id="LM  0065MU";std::copy(id.begin(),id.end(),b.begin()+6);b.back()=0xf7;
 for(int p=0;p<16;++p){multi::put(b,p,0,0x30);multi::put(b,p,1,192|p);multi::put(b,p,2,100);multi::put(b,p,3,64);multi::put(b,p,4,64);multi::put(b,p,5,32);multi::put(b,p,6,0x0c);multi::put(b,p,7,127);}
 multi::checksum(b);assert(multi::valid(b));return b;
}
int main(int argc,char** argv){
 assert(argc==2);std::ifstream f(argv[1],std::ios::binary);B voice((std::istreambuf_iterator<char>(f)),{});assert(validSessionVoice(voice));
 using R=ProjectRecall::Result;
 for(bool perf:{false,true}){
  auto target=ProjectRecall::normalise(perf?performance():voice,perf);auto other=target;other[105]^=1;pf::checksum(other);
  assert(!target.empty()&&target!=other);
  auto req=perf?pf::request():requestVoice();
  auto wrongDevice=target;wrongDevice[2]=1;auto stored=target;stored[30]=0;pf::checksum(stored);
  ProjectRecall r;std::vector<B> tx;int selected=0;
  auto send=[&](const B& b){assert(allowedBridgeTx(b));tx.push_back(b);return true;};
  auto select=[&](ProgramSelect p){assert(p.valid()&&p.performance==perf);++selected;return true;};
  auto tick=[&](uint64_t t,bool connected=true){r.tick(t,connected,send,select);};
  assert(r.start(target,perf,ProgramSelect{perf,0,0,1},true,100));
  tick(2899);assert(selected==0&&tx.empty());tick(2900);assert(selected==1&&tx.empty());
  tick(3500);assert(tx==std::vector<B>{req});
  r.receive(wrongDevice,3510);r.receive(stored,3511);tick(3600);assert(tx.size()==1);
  r.receive(other,3610);tick(4010);assert(tx.back()==remoteExit(true));tick(4110);assert(tx.back()==remoteExit(false));tick(4360);assert(tx.back()==target);
  tick(5010);assert(tx.back()==req);r.receive(target,5020);assert(r.active()&&r.result()==R::pending);
  tick(5420);tick(5520);assert(r.result()==R::verified&&!r.active()&&tx.back()==remoteExit(false));
  // Read-only reconnect: mismatch retains local target and generates no select, write, or EXIT.
  tx.clear();selected=0;assert(r.start(target,perf,{},false,10000));tick(10750);assert(tx==std::vector<B>{req}&&selected==0);
  r.receive(other,10800);assert(r.result()==R::mismatch&&!r.active()&&r.expected()==target);
  tick(11000);assert(tx.size()==1);
  tx.clear();assert(r.start(target,perf,{},false,12000));tick(12750);r.receive(target,12800);assert(r.result()==R::verified&&tx==std::vector<B>{req});
  // Failure, timeout and a subsequent reconnect cannot replay a write.
  tx.clear();assert(r.start(target,perf,ProgramSelect{perf,0,0,1},true,20000));tick(22800);tick(23400);tick(23401,false);assert(r.result()==R::failed);tick(24000);assert(tx==std::vector<B>{req});
  tx.clear();assert(r.start(target,perf,{},false,30000));tick(30750);tick(33300);assert(r.result()==R::failed&&tx.size()==1);
  tx.clear();assert(r.start(target,perf,ProgramSelect{perf,0,0,1},true,40000));r.changed();tick(44000);assert(tx.empty()&&r.result()==R::mismatch);
 }
 using namespace multi;
 auto b=mixer(),d1=change(b,0,Field::dry1,1),both=change(d1,0,Field::dry2,1);
 assert(valid(both)&&wire(both,0,6)==0x3c&&wire(both,0,0)==0x30&&wire(both,1,6)==0x0c);
 assert(differences(b,both)->size()==2&&mergeMixer(b,both)==both);
 auto patch=change(both,0,Field::sendSource,1);assert(change(patch,0,Field::dry1,0).empty());assert(wire(mergeMixer(b,patch),0,6)==0x4c);
 assert(differences(mergeMixer(b,patch),patch)->empty());
 Live live;std::vector<B> packets;assert(live.arm(b));
 auto send=[&](auto p){packets.push_back(p);return allowedBridgeTx(p);};
 assert(live.flush(both,3,send)==1&&packets.front()==packet(0,6,0x3c)&&live.settled(both));
 assert(live.flush(change(both,0,Field::dry2,0),3,send)==1&&packets.back()==packet(0,6,0x1c));
 auto hw=b;put(hw,0,6,0x03);multi::checksum(hw);assert(wire(mergeMixer(hw,both),0,6)==0x33);
 std::cout<<"v0.94 Voice/Performance recall, read-only reconnect, timeout, edit-buffer TX and Multi dry switch tests passed\n";
}
