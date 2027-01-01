#include "StudioCore/GraphDraft.h"
#include "StudioCore/LegacyProject.h"
#include "EditHistory.h"
#include <cassert>
using namespace sy85::studio;
namespace pf=sy85::pf;
static Bytes performance(){
 Bytes b(pf::wireSize);b[0]=0xf0;b[1]=0x43;b[3]=0x7a;b[4]=(b.size()-8)/128;b[5]=(b.size()-8)%128;
 std::string h="LM  0065PF";std::copy(h.begin(),h.end(),b.begin()+6);b[30]=127;b.back()=0xf7;
 std::string name="Mix Test";std::copy(name.begin(),name.end(),b.begin()+105);b[115]=100;
 for(int l=0;l<4;++l){
  const auto i=pf::layerOffset(l);b[i+2]=uint8_t(l!=1);b[i+3]=uint8_t(l);b[i+4]=99-l;
  b[i+5]=16;b[i+6]=64;b[i+7]=32;b[i+9]=50;b[i+12]=0;b[i+13]=127;b[i+14]=1;b[i+15]=127;
 }
 pf::checksum(b);assert(pf::layout(b));return b;
}
int main(){
 const auto raw=performance();
 auto p=preserveLegacyProject(sy85::encodeProjectState(true,{},raw,true));assert(p&&p->active);
 const auto inst=p->active;HierarchyView v(*p);
 assert(nativePerformanceRoot(v)&&performanceMixSource(p->graph,inst)&&*performanceMixSource(p->graph,inst)==raw);
 // Missing Voice backup does not imply missing Performance mix data.
 assert(p->graph.find(inst)->origin.unresolved);
 for(auto i:performanceCommonControls){
  PerformanceParameter key{-1,i};auto spec=performanceMixSpec(key);assert(spec);
  const int value=performanceMixValue(raw,key)==spec->max?spec->min:spec->max;
  auto next=performanceMixEdit(raw,key,value);assert(next&&pf::liveDifference(raw,*next)&&pf::layout(*next));
  assert(performanceMixValue(*next,key)==value);
  for(size_t j=0;j<raw.size();++j)if(j!=pf::common[i].offset&&j!=raw.size()-2)assert((*next)[j]==raw[j]);
  assert(!performanceMixEdit(raw,key,spec->max+1));
 }
 for(int l=0;l<4;++l)for(auto f:performanceLayerControls){
  PerformanceParameter key{l,int(f)};auto spec=performanceMixSpec(key);assert(spec);
  const int value=performanceMixValue(raw,key)==spec->max?spec->min:spec->max;
  auto next=performanceMixEdit(raw,key,value);assert(next&&pf::liveDifference(raw,*next)&&pf::layout(*next));
  assert(performanceMixValue(*next,key)==value);
  for(size_t j=0;j<raw.size();++j)if(j!=raw.size()-2&&!(j>=pf::layerOffset(l)&&j<pf::layerOffset(l)+pf::layerStride))assert((*next)[j]==raw[j]);
  assert(!performanceMixEdit(raw,key,spec->min-1));
 }
 assert(!performanceMixEdit(raw,{-1,2},1));assert(!performanceMixEdit(raw,{0,int(pf::Field::bank)},2));
 assert(!performanceMixEdit(raw,{4,int(pf::Field::volume)},1));assert(!performanceMixEdit({}, {0,int(pf::Field::volume)},1));
 const PerformanceParameter level{0,int(pf::Field::volume)},enable{0,int(pf::Field::enabled)};
 auto l=performanceMixEdit(raw,level,32);assert(l);
 auto sw=performanceMixEdit(raw,enable,0);assert(sw&&pf::singleLayerSwitchEdit(raw,*sw)==0);
 assert(pf::value(*sw,0,pf::Field::program)==pf::value(raw,0,pf::Field::program));
 // Existing coalescer accepts a single parameter and preserves exact bytes.
 pf::LiveStream stream;assert(stream.arm(raw));stream.edited(raw,*l);
 assert(stream.flush(*l,3,[&](const Bytes& packet){assert(packet.size()==11&&packet[5]==1&&packet[7]==2&&packet[9]==32);return true;})==1);
 assert(stream.settled(*l));
 const PerformanceEditTicket ticket{1,2,3};assert(performanceTicketMatches(ticket,ticket));
 assert(!performanceTicketMatches(PerformanceEditTicket{1,2,4},ticket));
 assert(!performanceTicketMatches(PerformanceEditTicket{1,3,3},ticket));
 assert(!performanceTicketMatches(PerformanceEditTicket{2,2,3},ticket));
 PerformanceDrag drag(ticket,raw,level);
 assert(!drag.request(enable,0,false,0));
 assert(drag.request(level,12,false,10)&&drag.request(level,32,true,20)&&*drag.pending==32);
 assert(!drag.request(level,64,false,21)&&!drag.expired(1019)&&drag.expired(1020));
 drag.accepted(*l);assert(drag.done()&&drag.expected==*l&&drag.initial==raw);
 sy85::EditHistory history;assert(history.record(drag.initial,drag.expected,ticket.epoch,true));
 Bytes current=*l;
 auto apply=[&](const Bytes& before,const Bytes& after,bool safe){assert(safe&&current==before&&pf::liveDifference(before,after));current=after;return true;};
 assert(history.step(current,ticket.epoch,false,apply)&&current==raw);
 assert(history.step(current,ticket.epoch,true,apply)&&current==*l);
 // A queued Redo after Undo may become ready only after MIDI flush.
 // The exact current bytes and same ticket are required the whole time.
 using State=PerformanceHistoryRequest::State;
 PerformanceHistoryRequest earlyRedo{ticket,raw,true,3500};
 assert(earlyRedo.state(ticket,true,true,false,100)==State::wait);
 assert(earlyRedo.state(ticket,true,true,true,200)==State::ready);
 assert(earlyRedo.state(PerformanceEditTicket{1,2,4},true,true,true,200)==State::cancel);
 assert(earlyRedo.state({},true,true,true,200)==State::cancel);
 assert(earlyRedo.state(ticket,false,true,true,200)==State::cancel);
 assert(earlyRedo.state(ticket,true,false,true,200)==State::cancel);
 assert(earlyRedo.state(ticket,true,true,false,3500)==State::cancel);
 // Graph pan goes through the native live mixer. Confirm both endpoints,
 // all four layer subgroups, and an early undo/redo of the exact pan edit.
 for(int layer=0;layer<4;++layer){
  PerformanceParameter pan{layer,int(pf::Field::pan)};
  auto left=performanceMixEdit(raw,pan,-31),right=performanceMixEdit(raw,pan,31);
  assert(left&&right);
  assert((*left)[pf::layerOffset(layer)+7]==1&&(*right)[pf::layerOffset(layer)+7]==63);
  pf::LiveStream panStream;assert(panStream.arm(raw));
  sy85::EditHistory panHistory;
  assert(panHistory.record(raw,*left,ticket.epoch,true));
  auto active=*left;panStream.edited(raw,active);
  auto flushPan=[&](int wire){
   assert(panStream.flush(active,3,[&](const Bytes& packet){
    assert(packet==Bytes({0xf0,0x43,0x10,0x29,1,uint8_t(layer+1),0,5,0,uint8_t(wire),0xf7}));return true;
   })==1);
   assert(panStream.settled(active));
  };
  flushPan(1);
  assert(panHistory.record(active,*right,ticket.epoch,true));
  panStream.edited(active,*right);active=*right;flushPan(63);
  auto stage=[&](const Bytes& before,const Bytes& after,bool safe){
   assert(safe&&active==before);panStream.edited(before,after);active=after;return true;
  };
  assert(panHistory.step(active,ticket.epoch,false,stage)&&active==*left);
  PerformanceHistoryRequest redoPan{ticket,active,true,3500};
  assert(redoPan.state(ticket,true,panHistory.can(active,ticket.epoch,true),panStream.settled(active),250)==State::wait);
  flushPan(1);
  assert(redoPan.state(ticket,true,panHistory.can(active,ticket.epoch,true),panStream.settled(active),350)==State::ready);
  assert(panHistory.step(active,ticket.epoch,true,stage)&&active==*right);flushPan(63);
 }

 GraphDraft d(*p);const auto rev=p->graph.find(inst)->revision;
 assert(!d.editPerformanceParameter(inst,rev+1,level,32,d.generation()));
 assert(!d.editPerformanceParameter(inst,rev,level,32,0));
 assert(d.editPerformanceParameter(inst,rev,level,32,d.generation()));
 assert(d.project().graph.find(inst)->origin.native==*l&&d.project().originalV1==p->originalV1);
 assert(d.project().graph.find(inst)->asset==p->graph.find(inst)->asset);
 assert(!nativePerformanceRoot(HierarchyView(d.project())));
 assert(d.enableLayer(inst,0,false,d.generation()));
 auto* node=d.project().graph.find(inst);
 assert(!d.project().graph.get<Instrument>(inst)->layers[0].enabled&&pf::value(node->origin.native,0,pf::Field::enabled)==0);
 auto encoded=project::encode(d.project());assert(encoded&&project::decode(*encoded)==d.project());
 assert(d.undo(d.generation())&&d.project().graph.find(inst)->origin.native==*l);
 assert(d.undo(d.generation())&&d.project().graph.find(inst)->origin.native==raw);
 assert(d.redo(d.generation())&&d.project().graph.find(inst)->origin.native==*l);
 // Graph range pages use the same existing live stream and enforce ordered
 // endpoints. Draft typed ranges and preserved wire bytes agree after undo.
 PerformanceParameter low{0,int(pf::Field::noteLow)},high{0,int(pf::Field::noteHigh)};
 auto limited=performanceMixEdit(raw,low,60);assert(limited&&pf::liveDifference(raw,*limited));
 assert(performanceMixBounds(*limited,high)->min==60&&!performanceMixEdit(*limited,high,59));
 auto split=performanceMixEdit(*limited,high,60);assert(split&&pf::liveDifference(*limited,*split));
 GraphDraft rangeDraft(*p);
 assert(rangeDraft.editPerformanceParameter(inst,rev,low,60,rangeDraft.generation()));
 assert(rangeDraft.project().graph.get<Instrument>(inst)->layers[0].low==60);
 assert(rangeDraft.undo(rangeDraft.generation())&&rangeDraft.project().graph.get<Instrument>(inst)->layers[0].low==0);
 // Whole-band split changes preserve every other byte, and both endpoints
 // undo together. Also check disjoint intervals in both directions.
 auto narrow=performanceKeyRangeEdit(raw,0,12,24);assert(narrow);
 auto moved=performanceKeyRangeEdit(*narrow,0,70,85);assert(moved&&pf::liveDifference(*narrow,*moved));
 assert(performanceKeyRangeEdit(*moved,0,12,24)==narrow);
 assert(!performanceKeyRangeEdit(raw,1,12,24)); // disabled layer
 assert(!performanceKeyRangeEdit(raw,4,12,24)&&!performanceKeyRangeEdit(raw,0,70,60));
 for(size_t j=0;j<raw.size();++j)if(j!=pf::layerOffset(0)+12&&j!=pf::layerOffset(0)+13&&j!=raw.size()-2)assert((*moved)[j]==raw[j]);
 GraphDraft bandDraft(*p);
 assert(!bandDraft.editPerformanceKeyRange(inst,rev+1,0,12,24,bandDraft.generation()));
 assert(bandDraft.editPerformanceKeyRange(inst,rev,0,12,24,bandDraft.generation()));
 auto bandRev=bandDraft.project().graph.find(inst)->revision;
 assert(bandDraft.editPerformanceKeyRange(inst,bandRev,0,70,85,bandDraft.generation()));
 auto layer=bandDraft.project().graph.get<Instrument>(inst)->layers[0];
 assert(layer.low==70&&layer.high==85&&bandDraft.project().graph.find(inst)->origin.native==*moved);
 assert(bandDraft.undo(bandDraft.generation())&&bandDraft.project().graph.find(inst)->origin.native==*narrow);
 assert(bandDraft.redo(bandDraft.generation())&&bandDraft.project().graph.find(inst)->origin.native==*moved);
 Project many=*p;Arrangement a;a.tracks[0]={inst,true,1,127};a.tracks[1]={inst,false,2,100};
 many.active=*many.graph.add("Arrangement",a);
 assert(!nativePerformanceRoot(HierarchyView(many)));
 GraphDraft nested(many);assert(!nested.editPerformanceParameter(inst,rev,level,32,nested.generation()));
 assert(nested.detachInstrument(0,nested.generation()));
 const auto independent=nested.project().graph.get<Arrangement>(many.active)->tracks[0].instrument;
 assert(nested.editPerformanceParameter(independent,nested.project().graph.find(independent)->revision,level,32,nested.generation()));
 assert(nested.project().graph.find(inst)->origin.native==raw);
 assert(nested.project().graph.find(independent)->origin.native==*l);
}
