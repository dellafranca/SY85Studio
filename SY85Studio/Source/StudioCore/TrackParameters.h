#pragma once
#include "PerformanceParameters.h"
#include "../Multi.h"

namespace sy85::studio {
namespace mu=sy85::multi;
struct TrackParameter {
 int track=-1;
 mu::Field field=mu::Field::volume;
 bool operator==(const TrackParameter&)const=default;
};
inline constexpr mu::Field trackFaders[]={mu::Field::volume,mu::Field::pan,mu::Field::tune,mu::Field::shift,mu::Field::send};
inline constexpr mu::Field trackSwitches[]={mu::Field::enabled,mu::Field::sendSource,mu::Field::dry1,mu::Field::dry2};
inline std::optional<MixSpec> trackMixSpec(TrackParameter key){
 if(key.track<0||key.track>=mu::parts)return {};
 switch(key.field){
 case mu::Field::volume:return MixSpec{"Volume",0,127};
 case mu::Field::pan:return MixSpec{"Pan",-31,32}; // 32 = inherit patch pan
 case mu::Field::tune:return MixSpec{"Fine tune",-63,63};
 case mu::Field::shift:return MixSpec{"Transpose",-63,63};
 case mu::Field::send:return MixSpec{"FX send",0,127};
 case mu::Field::enabled:return MixSpec{"Track enabled",0,1};
 case mu::Field::sendSource:return MixSpec{"Patch FX",0,1};
 case mu::Field::dry1:return MixSpec{"Dry 1",0,1};
 case mu::Field::dry2:return MixSpec{"Dry 2",0,1};
 default:return {};
 }
}
inline bool trackMixEditable(std::span<const uint8_t> raw,TrackParameter key){
 if(!trackMixSpec(key)||!mu::valid(raw))return false;
 if(key.field==mu::Field::enabled)return true;
 if(!mu::value(raw,key.track,mu::Field::enabled))return false;
 if((key.field==mu::Field::tune||key.field==mu::Field::shift)&&mu::drum(raw,key.track))return false;
 if((key.field==mu::Field::send||key.field==mu::Field::dry1||key.field==mu::Field::dry2)&&mu::value(raw,key.track,mu::Field::sendSource))return false;
 return true;
}
inline std::optional<Bytes> trackMixEdit(std::span<const uint8_t> raw,TrackParameter key,int value){
 const auto spec=trackMixSpec(key);
 if(!spec||!trackMixEditable(raw,key)||value<spec->min||value>spec->max)return {};
 auto next=mu::change(raw,key.track,key.field,value);
 if(next.empty()||mu::liveTarget(raw,next)!=next)return {};
 return next;
}
inline const Bytes* trackMixSource(const Graph& graph,Id arrangement){
 const auto* node=graph.find(arrangement);const auto* a=graph.get<Arrangement>(arrangement);
 if(!node||!a||node->origin.profile!="SY85"||!mu::valid(node->origin.native))return nullptr;
 // A native part index cannot be inferred from an independently remapped
 // graph track. Typed mixer fields and native data must agree.
 for(int t=0;t<mu::parts;++t)if(a->tracks[t].channel!=t+1||a->tracks[t].enabled!=bool(mu::value(node->origin.native,t,mu::Field::enabled))||
  a->tracks[t].volume!=mu::value(node->origin.native,t,mu::Field::volume))return nullptr;
 return &node->origin.native;
}
inline bool nativeMultiRoot(const HierarchyView& view){
 const auto id=view.project().active;const auto* n=view.node(id);
 return n&&n->origin.locator=="v1 Multi snapshot | part/channel labels are nominal"&&trackMixSource(view.project().graph,id);
}
// Reuse the same connection/recall/selection lease and bounded history
// request format as Performance; the exact native bytes keep modes distinct.
using TrackEditTicket=PerformanceEditTicket;
using TrackHistoryRequest=PerformanceHistoryRequest;
struct TrackDrag{
 TrackEditTicket ticket;
 Bytes initial,expected;
 TrackParameter key;
 std::optional<int> pending;
 bool released=false;
 uint64_t deadline=0;
 TrackDrag(TrackEditTicket t,const Bytes& raw,TrackParameter k):ticket(t),initial(raw),expected(raw),key(k){}
 bool request(TrackParameter k,int value,bool final,uint64_t now){
  if(released||k!=key||!trackMixEdit(expected,k,value))return false;
  pending=value;if(final){released=true;deadline=now+1000;}return true;
 }
 bool expired(uint64_t now)const{return released&&pending&&now>=deadline;}
 bool done()const{return released&&!pending;}
 void accepted(Bytes raw){expected=std::move(raw);pending.reset();}
};
}
