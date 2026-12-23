#include "Monitor.h"
#include "PerformanceLive.h"
#include "BridgeSafety.h"
#include <iostream>
#define CHECK(x) do{if(!(x)){std::cerr<<"Failed line "<<__LINE__<<": " #x "\n";return 1;}}while(0)
using namespace sy85::pf;
Bytes fixture(){
 Bytes b(wireSize,0);b[0]=240;b[1]=67;b[3]=122;b[4]=2;b[5]=26;b.back()=247;
 std::string id="LM  0065PF";std::copy(id.begin(),id.end(),b.begin()+6);
 b[30]=127;b[31]=0;b[33]=2;b[34]=50;b[35]=64;b[115]=100;
 for(int l=0;l<4;++l){auto i=layerOffset(l);b[i+1]=uint8_t(l);b[i+2]=1;b[i+3]=uint8_t(l+2);b[i+4]=100;b[i+5]=0x32;b[i+6]=64;b[i+7]=32;b[i+9]=90;b[i+13]=127;b[i+14]=1;b[i+15]=127;b[i+36]=12;}
 checksum(b);return b;
}
int main(){
 auto b=fixture();CHECK(layout(b));CHECK(capture(b));
 auto saved=b;
 for(int i=0;i<4;++i){
  auto candidate=sy85::candidateVoice(b,i,3,61);
  CHECK(layout(candidate)&&value(candidate,i,Field::enabled)==1&&value(candidate,i,Field::program)==61&&b==saved);
  CHECK(sy85::candidateVoice(b,i,0,63).empty());
  CHECK(sy85::candidateVoice(change(b,i,Field::enabled,0),i,0,2).empty());
 }
 LiveStream live;std::vector<Bytes> sent;
 auto send=[&](const Bytes& p){if(!sy85::allowedBridgeTx(p))return false;sent.push_back(p);return true;};
 for(int l=0;l<4;++l){
  auto off=change(b,l,Field::enabled,0);
  CHECK(singleLayerSwitchEdit(b,off)==l&&singleLayerSwitchEdit(off,b)==l);
  CHECK(singleLayerSwitchEdit(b,b)==-1);
  CHECK(singleLayerSwitchEdit(b,change(off,l,Field::volume,42))==-1);
  auto packet=editBuffer(off);CHECK(sy85::allowedBridgeTx(packet)&&capture(packet));
  CHECK(value(packet,l,Field::enabled)==0&&value(packet,l,Field::program)==value(b,l,Field::program));
  CHECK(singleLayerSwitchEdit(b,change(b,l,Field::volume,42))==-1);
 }
 auto target=change(b,1,Field::volume,40);
 CHECK(live.flush(target,3,send)==0&&sent.empty()); // recall/staging is silent
 CHECK(live.arm(b));live.edited(b,target);
 CHECK(live.flush(target,3,send)==1);
 CHECK(sent.back()==Bytes({0xf0,0x43,0x10,0x29,1,2,0,2,0,40,0xf7}));
 CHECK(live.flush(target,3,send)==0);
 // All supported addresses and bounds are accepted identically by bridge and app.
 for(size_t k=0;k<liveFields.size();++k){
  auto f=liveFields[k];for(int v:{f.min,f.max}){
   auto p=livePacket(k,v);auto m=parseLive(p);CHECK(m&&m->field==k&&m->value==v&&sy85::allowedBridgeTx(p));
   CHECK(!parseLive(livePacket(k,v,1)));CHECK(parseLive(livePacket(k,v,1),1));
  }
  CHECK(livePacket(k,f.max+1).empty());CHECK(livePacket(k,f.min-1).empty());
 }
 // Each layer field uses the exact dedicated parameter and the existing packed data.
 constexpr int expected[]={0,1,1,2,3,4,5,7,9,10,11,12};
 constexpr int editVals[]={4,17,0,40,-4,12,-12,55,24,70,20,90};
 for(int l=0;l<4;++l)for(size_t k=0;k<std::size(fields);++k){
  auto n=change(b,l,fields[k].field,editVals[k]);live.arm(b);sent.clear();live.edited(b,n);CHECK(live.active());
  auto count=live.flush(n,3,send);if(n==b){CHECK(count==0);continue;}CHECK(count==1);auto p=sent.front();CHECK(p[5]==l+1&&p[7]==expected[k]);
  if(fields[k].field==Field::program)CHECK(p[8]==1&&p[9]==17);
  if(fields[k].field==Field::enabled)CHECK(p[8]==0&&p[9]==l+2);
  if(fields[k].field==Field::detune)CHECK(p[9]==0x3c);
 }
 constexpr int commonParam[]={59,-1,-1,-1,18,19,28,29,30,31};
 for(size_t k=0;k<std::size(common);++k){
  if(k==2||k==3)continue;
  auto n=changeCommon(b,k,k==0?50:k==1?0:66);live.arm(b);sent.clear();live.edited(b,n);
  if(commonParam[k]<0){CHECK(!live.active()&&live.flush(n,3,send)==0);continue;}
  CHECK(live.flush(n,3,send)==1&&sent.back()[5]==0&&sent.back()[7]==commonParam[k]);
 }
 // Reported pan problem: exercise documented parameter 5 and all endpoints,
 // including roundtrip bulk bytes. Hardware response remains to be measured.
 for(int l=0;l<4;++l)for(int pan:{-31,-15,0,15,31}){
  auto n=change(b,l,Field::pan,pan);live.arm(b);sent.clear();live.edited(b,n);
  CHECK(value(n,l,Field::pan)==pan&&n[layerOffset(l)+7]==pan+32);
  if(pan==0){CHECK(live.flush(n,3,send)==0);continue;}
  CHECK(live.flush(n,3,send)==1);
  CHECK(sent.back()==Bytes({0xf0,0x43,0x10,0x29,1,uint8_t(l+1),0,5,0,uint8_t(pan+32),0xf7}));
  auto received=b;live.arm(received);
  CHECK(live.receive(received,sent.back())==LiveStream::Rx::accepted&&received==n);
  CHECK(live.flush(received,3,send)==0);
 }
 // Burst coalescing and budget, preserving independent layer edits.
 target=b;live.arm(b);sent.clear();
 for(int i=0;i<100;++i){auto n=change(target,0,Field::volume,i);live.edited(target,n);target=std::move(n);}
 for(int l=1;l<4;++l){auto n=change(target,l,Field::volume,55);live.edited(target,n);target=std::move(n);}
 CHECK(live.flush(target,3,send)==3);CHECK(live.flush(target,3,send)==1);CHECK(sent.size()==4);CHECK(sent[0][9]==99);
 CHECK(live.flush(target,3,send)==0);
 // Note range transitions send upper limit first when needed, even when lower is scanned first.
 auto narrow=change(b,0,Field::noteHigh,10);auto moved=change(change(narrow,0,Field::noteHigh,100),0,Field::noteLow,80);
 live.arm(narrow);sent.clear();live.edited(narrow,moved);CHECK(live.flush(moved,3,send)==1&&sent[0][7]==10);CHECK(live.flush(moved,3,send)==1&&sent[1][7]==9);
 // RX updates both state and shadow; no MIDI echo.
 live.arm(b);target=b;sent.clear();Bytes rx{0xf0,0x43,0x10,0x29,1,2,0,2,0,17,0xf7};
 CHECK(live.receive(target,rx)==LiveStream::Rx::accepted);CHECK(target==change(b,1,Field::volume,17));CHECK(live.flush(target,3,send)==0&&sent.empty());CHECK(live.receive(target,rx)==LiveStream::Rx::ignored);
 // Maintainer's physical SY85 capture: layer B 63, then layer A 25.
 live.arm(b);target=b;sent.clear();
 CHECK(live.receive(target,Bytes{0xf0,0x43,0x10,0x29,1,2,0,2,0,63,0xf7})==LiveStream::Rx::accepted);
 CHECK(live.receive(target,Bytes{0xf0,0x43,0x10,0x29,1,1,0,2,0,25,0xf7})==LiveStream::Rx::accepted);
 CHECK(target==change(change(b,1,Field::volume,63),0,Field::volume,25));
 CHECK(live.flush(target,3,send)==0&&sent.empty());
 // Restore the previous conflict-test starting state.
 live.arm(b);target=b;CHECK(live.receive(target,rx)==LiveStream::Rx::accepted);
 // Conflicting physical and pending UI changes disarm, with local bytes retained.
 auto n=change(target,1,Field::volume,60);live.edited(target,n);target=n;
 CHECK(live.receive(target,rx)==LiveStream::Rx::ignored);
 rx[9]=44;CHECK(live.receive(target,rx)==LiveStream::Rx::conflict&&!live.active());CHECK(value(target,1,Field::volume)==60);
 // Alias slot and explicit internal reassignment are lossless local edits.
 auto alias=b;const auto pos=layerOffset(1);alias[pos+1]=0x11;checksum(alias);
 for(auto selected:{selectReferencedSlot(alias,1,(alias[pos+3]+1)%63),selectInternalBank(alias,1,2)}){
  CHECK(aliasAssignmentEdit(alias,selected)&&!liveDifference(alias,selected));
  live.arm(alias);sent.clear();live.edited(alias,selected);
  CHECK(!live.active()&&live.flush(selected,3,send)==0&&sent.empty());
  CHECK(sy85::allowedBridgeTx(editBuffer(selected)));
 }
 live.arm(alias);auto level=change(alias,1,Field::volume,17);sent.clear();live.edited(alias,level);
 CHECK(live.active()&&live.flush(level,3,send)==1&&sent.size()==1);
 // Unknown flags and unknown offsets preserved, and never transmitted.
 auto flags=b;flags[layerOffset(0)+2]=0x41;checksum(flags);n=change(flags,0,Field::enabled,0);CHECK(n[layerOffset(0)+2]==0x40);live.arm(flags);live.edited(flags,n);CHECK(!live.active());
 flags=b;flags[layerOffset(0)+5]=0x72;checksum(flags);n=change(flags,0,Field::detune,-2);live.arm(flags);live.edited(flags,n);CHECK(!live.active()&&n[layerOffset(0)+5]==0x7a);
 n=b;n[layerOffset(3)+36]=25;checksum(n);live.arm(b);live.edited(b,n);CHECK(!live.active());
 // Explicit algorithm selection may cross transport, but is deliberately excluded from live parameter mutation. Other unsupported packets must not cross either gate.
 for(auto p:std::vector<Bytes>{{0xf0,0x43,0x10,0x29,1,0,0,2,0,5,0xf7}, // algorithm
  {0xf0,0x43,0x10,0x29,1,1,0,1,0,63,0xf7}, // reserved program
  {0xf0,0x43,0x10,0x29,1,1,0,0,0,8,0xf7}, // card bank
  {0xf0,0x43,0x10,0x29,1,1,0,3,0,64,0xf7}, // unknown detune bits
  {0xf0,0x43,0x10,0x29,1,5,0,2,0,10,0xf7}, // wrong subgroup
  {0xf0,0x43,0x10,0x29,1,1,1,2,0,10,0xf7}, // unknown parameter
  {0xf0,0x43,0x10,0x29,1,0,0,18,0,101,0xf7}}){
  CHECK(sy85::allowedBridgeTx(p)==sy85::fx::isTypePacket(p));live.arm(b);target=b;CHECK(live.receive(target,p)==LiveStream::Rx::conflict&&!live.active()&&target==b);
 }
 // Transport failure or explicit disarm never replays stale edits.
 live.arm(b);target=change(b,0,Field::volume,1);
 CHECK(live.flush(target,3,[](const Bytes&){return false;})==0&&!live.active());
 CHECK(live.flush(target,3,send)==0);
 live.arm(b);live.edited(b,target);live.disarm();CHECK(live.flush(target,3,send)==0);
 auto stored=b;stored[30]=0;stored[31]=12;checksum(stored);CHECK(!sy85::allowedBridgeTx(stored));CHECK(sy85::allowedBridgeTx(editBuffer(stored)));
 std::cout<<"Performance live allowlist, 51 wire addresses, layer flags, coalescing, limits, RX, conflict and disarm verified\n";
}
