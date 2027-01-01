#include "StudioCore/GraphDraft.h"
#include "StudioCore/LegacyProject.h"
#include "EditHistory.h"
#include <cassert>
using namespace sy85::studio;
static Bytes multi(){
 Bytes b(mu::wireSize);b[0]=0xf0;b[1]=0x43;b[3]=0x7a;b[4]=(b.size()-8)/128;b[5]=(b.size()-8)%128;
 std::string h="LM  0065MU";std::copy(h.begin(),h.end(),b.begin()+6);b[31]=2;b.back()=0xf7;
 std::string name="Mix Test";std::copy(name.begin(),name.end(),b.begin()+105);
 for(int t=0;t<16;++t){
  mu::put(b,t,0,0x10);mu::put(b,t,1,0xc0);mu::put(b,t,2,100);
  mu::put(b,t,3,64);mu::put(b,t,4,64);mu::put(b,t,5,32);
  mu::put(b,t,6,0x0c);mu::put(b,t,7,127);
 }
 mu::checksum(b);assert(mu::valid(b));return b;
}
int main(){
 const auto raw=multi();auto p=preserveLegacyProject(sy85::encodeProjectState(true,{}, {},false,raw,true));assert(p&&p->active);
 const auto id=p->active;HierarchyView v(*p);assert(nativeMultiRoot(v));assert(*trackMixSource(p->graph,id)==raw);
 for(int t=0;t<16;++t){
  for(auto field:trackFaders){
   const TrackParameter k{t,field};const auto s=trackMixSpec(k);assert(s&&trackMixEditable(raw,k));
   auto next=trackMixEdit(raw,k,s->min);assert(next&&mu::valid(*next)&&mu::value(*next,t,field)==s->min);
   for(size_t i=0;i<raw.size();++i)if(i!=raw.size()-2&&!(i>=mu::start+t*mu::stride&&i<mu::start+(t+1)*mu::stride))assert((*next)[i]==raw[i]);
   assert(!trackMixEdit(raw,k,s->max+1));
  }
  const auto pan=TrackParameter{t,mu::Field::pan};
  for(int value:{-31,31,32}){
   auto next=trackMixEdit(raw,pan,value);assert(next);
   mu::Live live;assert(live.arm(raw));assert(live.flush(*next,3,[&](const Bytes& packet){
    assert(packet==mu::packet(t,5,value==32?96:value+32));return true;
   })==1&&live.settled(*next));
  }
  auto dry=trackMixEdit(raw,{t,mu::Field::dry1},1);assert(dry&&mu::wire(*dry,t,6)==0x1c);
  auto both=trackMixEdit(*dry,{t,mu::Field::dry2},1);assert(both&&mu::wire(*both,t,6)==0x3c);
  auto inherit=trackMixEdit(*both,{t,mu::Field::sendSource},1);assert(inherit&&mu::wire(*inherit,t,6)==0x7c);
  assert(!trackMixEdit(*inherit,{t,mu::Field::dry1},0)&&!trackMixEdit(*inherit,{t,mu::Field::send},0));
  auto restored=trackMixEdit(*inherit,{t,mu::Field::sendSource},0);assert(restored==both);
  auto off=trackMixEdit(raw,{t,mu::Field::enabled},0);assert(off&&!mu::value(*off,t,mu::Field::enabled));
  assert(!trackMixEdit(*off,{t,mu::Field::volume},1));
 }
 auto drum=raw;mu::put(drum,0,1,255);mu::checksum(drum);assert(mu::drum(drum,0));assert(!trackMixEdit(drum,{0,mu::Field::tune},1));
 assert(!trackMixEdit(raw,{16,mu::Field::volume},1));assert(!trackMixEdit(raw,{1,mu::Field::program},1));
 const TrackParameter volume{4,mu::Field::volume};const TrackEditTicket ticket{1,2,3};
 TrackDrag drag(ticket,raw,volume);auto next=trackMixEdit(raw,volume,22);assert(next);
 assert(drag.request(volume,50,false,10)&&drag.request(volume,22,true,20)&&*drag.pending==22);
 assert(drag.expired(1020)&&!drag.expired(1019));drag.accepted(*next);assert(drag.done());
 mu::Live live;assert(live.arm(raw));auto current=*next;
 assert(live.flush(current,3,[&](const Bytes& packet){assert(packet==mu::packet(4,2,22));return true;})==1);
 sy85::EditHistory history;assert(history.record(raw,*next,1,true));
 auto apply=[&](const Bytes& before,const Bytes& after,bool safe){assert(before==current&&safe);current=after;return true;};
 assert(history.step(current,1,false,apply)&&current==raw);
 TrackHistoryRequest redo{ticket,current,true,3500};
 assert(redo.state(ticket,true,history.can(current,1,true),live.settled(current),100)==TrackHistoryRequest::State::wait);
 assert(live.flush(current,3,[&](const Bytes& b){return b==mu::packet(4,2,100);})==1);
 assert(redo.state(ticket,true,history.can(current,1,true),live.settled(current),200)==TrackHistoryRequest::State::ready);
 assert(redo.state(TrackEditTicket{1,2,4},true,true,true,200)==TrackHistoryRequest::State::cancel);
 assert(history.step(current,1,true,apply)&&current==*next);
 GraphDraft draft(*p);const auto rev=p->graph.find(id)->revision;
 assert(!draft.editTrackParameter(id,rev+1,volume,22,draft.generation()));
 assert(!draft.editTrackParameter(id,rev,volume,22,0));
 assert(draft.editTrackParameter(id,rev,volume,22,draft.generation()));
 assert(draft.project().graph.get<Arrangement>(id)->tracks[4].volume==22&&*trackMixSource(draft.project().graph,id)==*next);
 assert(!nativeMultiRoot(HierarchyView(draft.project())));
 assert(draft.enableTrack(4,false,draft.generation()));
 assert(!draft.project().graph.get<Arrangement>(id)->tracks[4].enabled&&trackMixSource(draft.project().graph,id));
 assert(draft.project().originalV1==p->originalV1);
 auto bytes=project::encode(draft.project());assert(bytes&&project::decode(*bytes)==draft.project());
 assert(draft.undo(draft.generation())&&*trackMixSource(draft.project().graph,id)==*next);
 assert(draft.undo(draft.generation())&&*trackMixSource(draft.project().graph,id)==raw);
 assert(draft.redo(draft.generation())&&*trackMixSource(draft.project().graph,id)==*next);
}
