#include "Monitor.h"
#include "MidiActivity.h"
#include "BridgeSafety.h"
#include <iostream>
#define CHECK(x) do{if(!(x)){std::cerr<<"Failed line "<<__LINE__<<": " #x "\n";return 1;}}while(0)
using namespace sy85;
int main(){
 MidiActivityMailbox mailbox;MidiActivityHold hold;
 CHECK(midiActivityBit(0)==0&&midiActivityBit(17)==0);
 for(int ch=1;ch<=16;++ch){
  std::array<uint8_t,3> b{uint8_t(0x90+ch-1),60,100};
  CHECK(noteOnActivity(b)==midiActivityBit(ch));mailbox.publish(noteOnActivity(b));
  b[2]=0;CHECK(noteOnActivity(b)==0);
  b[0]=uint8_t(0x80+ch-1);b[2]=100;CHECK(noteOnActivity(b)==0);
  b[0]=uint8_t(0xb0+ch-1);CHECK(noteOnActivity(b)==0);
  b[0]=uint8_t(0x90+ch-1);b[1]=128;CHECK(noteOnActivity(b)==0);
  b[1]=60;b[2]=128;CHECK(noteOnActivity(b)==0);
  CHECK(noteOnActivity(std::span<const uint8_t>(b.data(),2))==0);
 }
 CHECK(mailbox.take()==0xffffu&&mailbox.take()==0);
 mailbox.publish(0xffff0000u);CHECK(mailbox.take()==0);
 const auto a=midiActivityBit(1),z=midiActivityBit(16);
 CHECK(hold.update(a|z,100)==(a|z));CHECK(hold.update(z,299)==(a|z));
 CHECK(hold.update(0,300)==z);CHECK(hold.update(0,499)==0);
 CHECK(hold.update(a,500)==a);hold.reset();CHECK(hold.update(0,501)==0);
 CHECK(hold.update(z,800)==z&&hold.update(0,10)==0);
 // Explicit first-use fallback never replaces existing unidentified data.
 SlotHistory initial;
 for(bool perf:{false,true})for(int ch=1;ch<=16;++ch){
  auto first=modeRecallTarget(initial,perf,true,true,ch,true);
  CHECK(first&&first->performance==perf&&first->bank==0&&first->slot==0&&first->channel==ch);
  CHECK(!modeRecallTarget(initial,perf,false,true,ch,true));
  CHECK(!modeRecallTarget(initial,perf,false,false,ch,true));
  CHECK(!modeRecallTarget(initial,perf,true,true,ch,false));
 }
 CHECK(!modeRecallTarget(initial,true,true,true,0,true));
 SlotHistory h;
 h.begin({false,3,62,16},1);CHECK(!h.confirm(false,2)&&!h.last[0]);
 h.begin({false,2,5,1},2);CHECK(h.confirm(false,2));
 h.begin({true,1,12,1},2);CHECK(h.confirm(true,2));
 h.begin({true,0,1,1},2);CHECK(!h.confirm(false,2)&&h.last[0]->slot==5&&h.last[1]->slot==12);
 auto recalled=modeRecallTarget(h,true,false,true,1,true);
 CHECK(recalled&&recalled->bank==1&&recalled->slot==12);
 CHECK(!modeRecallTarget(h,true,false,false,1,true));
 CHECK(!modeRecallTarget(h,true,false,true,2,true));
 CHECK(!modeRecallTarget(h,true,false,true,1,false));
 Monitor m;
 for(int p=0;p<16;++p){
  m.toggle(p,0);CHECK(m.silent(p));m.toggle(p,0);CHECK(!m.active());
  m.toggle(p,1);CHECK(!m.silent(p)&&m.silent((p+1)%16));m.toggle(p,2);CHECK(!m.active());
  for(int v:{0,1,99,127}){
   auto b=monitorLevel(true,p,v);auto x=multi::parse(b);
   CHECK(allowedBridgeTx(b)&&x&&x->part==p&&x->param==2&&x->value==v);
   if(p<4){auto a=monitorLevel(false,p,v);auto y=pf::parseLive(a);
    CHECK(allowedBridgeTx(a)&&y&&a[5]==p+1&&a[7]==2&&y->value==v);}
  }
 }
 m.toggle(1,0);m.toggle(3,1);m.toggle(4,1);CHECK(m.silent(1)&&!m.silent(3)&&!m.silent(4));
 m.toggle(0,2);CHECK(m.silent(1)&&!m.silent(5));m.toggle(0,3);CHECK(!m.active());
 NoteClock n;std::vector<std::array<int,4>> events;
 auto emit=[&](int c,int k,int v,int t){events.push_back({c,k,v,t});};
 CHECK(!n.start(17,60,90,45));CHECK(n.start(16,60,90,45));n.cancel();n.render(64,emit);CHECK(events.empty());
 CHECK(n.start(1,61,90,45));n.render(32,emit);CHECK(!n.start(2,60,90,1));n.render(32,emit);
 CHECK(events.size()==2&&events[1][0]==1&&events[1][1]==61&&events[1][2]==0&&events[1][3]==13);
 CHECK(n.start(16,60,90,100));n.render(10,emit);n.cancel();n.render(1,emit);n.render(1,emit);
 CHECK(events.size()==4&&events[3][0]==16&&events[3][2]==0&&events[3][3]==0);
 std::cout<<"Monitor, slot, note lifecycle and passive 16-channel activity checks passed\n";
}