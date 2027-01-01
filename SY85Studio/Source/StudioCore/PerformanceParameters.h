#pragma once
#include "HierarchyView.h"
#include "../PerformanceLive.h"

namespace sy85::studio {
// Performance mix parameters belong to the Instrument, not to its Sound.
struct PerformanceParameter {
 int layer=-1; // -1: common field; 0..3: native layer
 int index=0; // common index or pf::Field
 bool operator==(const PerformanceParameter&)const=default;
};
inline constexpr int performanceCommonControls[]={0,4,5,6,7,8,9};
inline constexpr sy85::pf::Field performanceLayerControls[]={
 sy85::pf::Field::volume,sy85::pf::Field::pan,sy85::pf::Field::detune,sy85::pf::Field::shift,sy85::pf::Field::send};
inline constexpr sy85::pf::Field performanceRangeControls[]={
 sy85::pf::Field::noteLow,sy85::pf::Field::noteHigh,sy85::pf::Field::velLow,sy85::pf::Field::velHigh};
inline constexpr bool performanceRange(PerformanceParameter key){
 if(key.layer<0||key.layer>=4)return false;
 for(auto f:performanceRangeControls)if(key.index==int(f))return true;
 return false;
}
inline constexpr bool performanceSwitch(PerformanceParameter key){
 return key.layer>=0&&key.layer<4&&key.index==int(sy85::pf::Field::enabled);
}
struct MixSpec {const char* name;int min,max;};
inline std::optional<MixSpec> performanceMixSpec(PerformanceParameter key){
 if(key.layer==-1){
  for(auto index:performanceCommonControls)if(key.index==index){
   const auto& s=sy85::pf::common[index];return MixSpec{s.name,s.min,s.max};
  }
 }else if(key.layer>=0&&key.layer<4){
  for(auto field:performanceLayerControls)if(key.index==int(field)){
   const auto& s=sy85::pf::spec(field);return MixSpec{s.name,s.min,s.max};
  }
  if(performanceRange(key)){const auto& s=sy85::pf::spec(sy85::pf::Field(key.index));return MixSpec{s.name,s.min,s.max};}
  if(performanceSwitch(key))return MixSpec{"Layer enabled",0,1};
 }
 return {};
}
inline int performanceMixValue(std::span<const uint8_t> raw,PerformanceParameter key){
 if(!performanceMixSpec(key)||!sy85::pf::layout(raw))throw std::invalid_argument("Invalid Performance mix field");
 return key.layer==-1?raw[sy85::pf::common[key.index].offset]:sy85::pf::value(raw,key.layer,sy85::pf::Field(key.index));
}
inline std::optional<MixSpec> performanceMixBounds(std::span<const uint8_t> raw,PerformanceParameter key){
 auto result=performanceMixSpec(key);if(!result||!sy85::pf::layout(raw))return {};
 using F=sy85::pf::Field;
 if(performanceRange(key)){
  const auto v=[&](F f){return sy85::pf::value(raw,key.layer,f);};
  switch(F(key.index)){
   case F::noteLow:result->max=v(F::noteHigh);break;
   case F::noteHigh:result->min=v(F::noteLow);break;
   case F::velLow:result->max=v(F::velHigh);break;
   case F::velHigh:result->min=v(F::velLow);break;
   default:break;
  }
 }
 return result;
}
inline std::optional<Bytes> performanceMixEdit(std::span<const uint8_t> raw,PerformanceParameter key,int value){
 const auto spec=performanceMixBounds(raw,key);
 if(!spec||!sy85::pf::layout(raw)||value<spec->min||value>spec->max)return {};
 try{
  auto next=key.layer==-1?sy85::pf::changeCommon(raw,size_t(key.index),value):
   sy85::pf::change(raw,key.layer,sy85::pf::Field(key.index),value);
  // Layer switches use the proven explicit edit-buffer transfer, not the
  // packed live message. Other controls must be exactly representable.
  if(!performanceSwitch(key)&&!sy85::pf::liveDifference(raw,next))return {};
  return next;
 }catch(...){return {};}
}
// Whole keyboard band edits form one valid native transaction. Move the
// safe endpoint first when the new interval lies beyond the old interval.
inline std::optional<Bytes> performanceKeyRangeEdit(std::span<const uint8_t> raw,int layer,int low,int high){
 using F=sy85::pf::Field;
 if(low<0||high>127||low>high||!sy85::pf::layerUiEditable(raw,layer,false))return {};
 try{
  Bytes next(raw.begin(),raw.end());
  if(low>sy85::pf::value(next,layer,F::noteHigh))next=sy85::pf::change(next,layer,F::noteHigh,high);
  next=sy85::pf::change(next,layer,F::noteLow,low);
  next=sy85::pf::change(next,layer,F::noteHigh,high);
  if(!sy85::pf::liveDifference(raw,next))return {};
  return next;
 }catch(...){return {};}
}
inline const Bytes* performanceMixSource(const Graph& graph,Id instrument){
 const auto* n=graph.find(instrument);
 // Missing Voice backups do not invalidate the Performance mix bytes.
 return n&&n->kind()==Kind::instrument&&n->origin.profile=="SY85"&&sy85::pf::layout(n->origin.native)?&n->origin.native:nullptr;
}
inline bool nativePerformanceRoot(const HierarchyView& view){
 const auto b=view.branch();const auto* node=view.node(b.instrument);
 return !b.track&&b.root==b.instrument&&node&&node->origin.locator=="v1 Performance snapshot | not an addressed backup"&&
  performanceMixSource(view.project().graph,b.instrument);
}
struct PerformanceEditTicket {
 uint64_t epoch=0,recall=0,selection=0;
 bool operator==(const PerformanceEditTicket&)const=default;
};
inline bool performanceTicketMatches(const std::optional<PerformanceEditTicket>& current,PerformanceEditTicket requested){
 return current&&*current==requested;
}
// An early history shortcut may wait for the previous MIDI edit to settle,
 // but must never be applied to a changed snapshot, connection or selection.
struct PerformanceHistoryRequest {
 PerformanceEditTicket ticket;
 Bytes expected;
 bool redo=false;
 uint64_t deadline=0;
 enum class State {cancel,wait,ready};
 State state(const std::optional<PerformanceEditTicket>& current,bool context,bool available,bool settled,uint64_t now)const{
  if(!context||!available||!performanceTicketMatches(current,ticket)||now>=deadline)return State::cancel;
  return settled?State::ready:State::wait;
 }
};
// Stage only the latest requested value through the existing live coalescer.
struct PerformanceDrag {
 PerformanceEditTicket ticket;
 Bytes initial,expected;
 PerformanceParameter key;
 std::optional<int> pending;
 bool released=false;
 uint64_t deadline=0;
 PerformanceDrag(PerformanceEditTicket t,const Bytes& b,PerformanceParameter k):ticket(t),initial(b),expected(b),key(k){}
 bool request(PerformanceParameter k,int value,bool final,uint64_t now){
  if(released||k!=key||performanceSwitch(k)||!performanceMixEdit(expected,k,value))return false;
  pending=value;if(final){released=true;deadline=now+1000;}return true;
 }
 bool expired(uint64_t now)const{return released&&pending&&now>=deadline;}
 bool done()const{return released&&!pending;}
 void accepted(Bytes after){expected=std::move(after);pending.reset();}
};
}
