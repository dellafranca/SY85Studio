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
