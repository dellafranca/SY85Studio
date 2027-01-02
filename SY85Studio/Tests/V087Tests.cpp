#include "PreviewCommand.h"
#include "KeyActivity.h"
#include "BridgeState.h"
#include "Monitor.h"
#include "MusicalValues.h"
#include "BridgeSafety.h"
#include <cassert>
#include <fstream>
#include <iostream>
#include <iterator>
using namespace sy85;
int main(int argc,char** argv){
 assert(argc==2);
 // Preview is a bounded, separately validated command, not general MIDI.
 for(int ch=1;ch<=16;++ch){
  PreviewNote p{ch,60,90};
  auto b=previewPacket(p);auto decoded=parsePreviewPacket(b);
  assert(decoded&&decoded->channel==ch&&decoded->key==60&&decoded->velocity==90&&!allowedBridgeTx(b));
  b[5]=0;assert(!parsePreviewPacket(b));
  b[5]=17;assert(!parsePreviewPacket(b));
 }
 assert(previewPacket({1,128,90}).empty()&&previewPacket({1,60,0}).empty());
 TimedPreview clock;std::vector<std::array<int,3>> emits;
 auto emit=[&](PreviewNote n,bool on){emits.push_back({n.channel,n.key,on?1:0});};
 clock.start({2,60,90},100,emit);clock.tick(549,emit);assert(emits.size()==1);
 clock.tick(550,emit);assert(emits.size()==2&&emits[1][0]==2&&emits[1][2]==0);
 clock.start({16,61,1},600,emit);clock.start({1,62,127},610,emit);
 assert(emits.size()==5&&emits[3][0]==16&&emits[3][2]==0);clock.stop(emit);assert(emits.size()==6&&emits.back()[2]==0);
 // Auto-preview is explicitly requested by a browser click. It waits for
 // confirmation and a settled route, is one-shot, and cannot play stale slots.
 ProgramPreview preview;ProgramSelect a{false,0,8,1},b{true,1,3,2};
 assert(!preview.take(1,100,true,true));
 preview.begin(a,1,100);assert(!preview.take(1,101,true,true));
 preview.verify(a,1,150);assert(!preview.take(1,151,true,false));
 auto play=preview.take(1,200,true,true);assert(play&&ProgramPreview::same(*play,a));
 assert(!preview.take(1,201,true,true));
 preview.begin(a,1,300);preview.begin(b,1,310);preview.verify(a,1,320);
 assert(!preview.take(1,321,true,true)); // old reply cannot audition the new patch
 preview.begin(b,1,400);preview.verify(b,1,450);
 assert(!preview.take(2,451,true,true)); // new connection
 preview.begin(a,2,500);preview.verify(a,2,550);
 assert(!preview.take(2,551,false,true)); // graph/mode/channel/patch changed
 preview.begin(a,2,600);preview.verify(a,2,650);
 assert(!preview.take(2,5600,true,true)); // bounded even if busy
 preview.begin(a,2,6000);preview.cancel();preview.verify(a,2,6100);
 assert(!preview.take(2,6101,true,true)); // opt out or another navigation action
 // Held notes on multiple channels, zero-velocity release, short-note pulse, all notes off.
 KeyActivity keys;
 auto key=[&](uint8_t st,uint8_t n,uint8_t vel){std::array<uint8_t,3> b{st,n,vel};keys.observe(b);};
 key(0x90,60,90);auto first=keys.event();assert((first&127)==60&&(first&128)&&keys.snapshot()[60]);
 key(0x91,60,90);assert(keys.event()!=first);key(0x90,60,0);assert(keys.snapshot()[60]);
 key(0x81,60,0);assert(!keys.snapshot()[60]);key(0x90,61,90);key(0x80,61,0);
 assert(keys.snapshot()[61]&&!keys.snapshot()[61]);key(0x92,62,90);keys.snapshot();key(0xb2,123,0);assert(!keys.snapshot()[62]);
 key(0x90,0,1);key(0x9f,127,127);keys.clear();assert(!keys.snapshot()[0]&&!keys.snapshot()[127]);
 // Suppress only the muted logical level, never another channel or pan; exercise 1 and 16.
 Monitor m;m.toggle(0,0);m.toggle(15,0);
 assert(suppressMonitorLevel(m,true,multi::packet(0,2,80)));
 assert(suppressMonitorLevel(m,true,multi::packet(15,2,80)));
 assert(!suppressMonitorLevel(m,true,multi::packet(1,2,80)));
 assert(!suppressMonitorLevel(m,true,multi::packet(0,5,63)));
 assert(suppressMonitorLevel(m,false,monitorLevel(false,0,80)));
 assert(!suppressMonitorLevel(m,false,monitorLevel(false,1,80)));
 m.toggle(0,3);assert(!suppressMonitorLevel(m,true,multi::packet(0,2,80)));
 // Actual pan limits and VCE bit from manual (MUL$CH$PAN number 5).
 for(int part=0;part<16;++part)for(int pan:{1,32,63,64,127}){
  auto b=multi::packet(part,5,pan);auto decoded=multi::parse(b);
  assert(decoded&&decoded->part==part&&decoded->param==5&&decoded->value==pan&&allowedBridgeTx(b));
 }
 // New slot metadata wraps legacy state; never serializes proof, mute or hardware commands.
 std::ifstream in(argv[1],std::ios::binary);std::vector<uint8_t> voice((std::istreambuf_iterator<char>(in)),{});
 assert(validSessionVoice(voice));auto old=encodeProjectState(true,voice);
 std::array<std::optional<ProgramSelect>,2> slots{ProgramSelect{false,2,5,1},std::nullopt};
 auto saved=encodeStateWithSlots(old,slots);auto read=decodeProjectState(saved);
 assert(read&&read->voice==voice&&read->bridge&&read->slots[0]&&read->slots[0]->slot==5&&read->slots[0]->bank==2);
 assert(!decodeProjectState(old)->slots[0]);assert(saved.size()==old.size()+16);
 auto invalid=saved;invalid[11]=0;assert(!decodeProjectState(invalid));
 invalid=saved;invalid[12]=1;assert(!decodeProjectState(invalid));
 assert(encodeStateWithSlots(saved,slots).empty());
 assert(encodeStateWithSlots(old,{std::nullopt,ProgramSelect{true,0,1,1}}).empty());
 // Coordinate endpoints are inclusive, with 128 MIDI notes.
 for(int n=0;n<128;++n){
  auto x=ui::noteBoundary(n,1024);assert(ui::rangeNote(x+4,1024)==n);
  assert(ui::rangeNote(ui::noteBoundary(n+1,1024),1024,false)==n);
 }
 std::cout<<"v0.87 preview, note activity, monitor level isolation, pan wire and project slot metadata passed\n";
}
