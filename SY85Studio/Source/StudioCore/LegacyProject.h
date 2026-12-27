#pragma once
#include "DeviceAdapter.h"
#include "../BridgeState.h"
#include "../NativeVoice.h"

namespace sy85::studio {
// SY85 v1 host-state migration: exact original bytes survive even when the
// graph cannot yet interpret a dependency. This is NOT a live librarian read.
class Sy85LegacyAdapter final:public DeviceAdapter {
public:
 std::string_view profile()const noexcept override{return "SY85";}
 std::optional<Project> importLegacyState(std::span<const uint8_t> bytes)const override{
  auto state=sy85::decodeProjectState(bytes);
  if(!state)return {};
  Project p;p.originalV1=Bytes(bytes.begin(),bytes.end());
  Id voice=none,performance=none,multi=none;
  auto origin=[](std::string locator,Bytes native,bool unresolved){
   return Origin{"SY85",std::move(locator),std::move(native),unresolved};
  };
  if(!state->voice.empty()){
   const auto ref=sy85::nativeVoice(state->voice).wave;
   auto w=p.graph.add("Native waveform (unresolved)",Waveform{},
     origin("voice waveform reference",{ref.bank,ref.first,ref.second},true));
   if(!w)return {};
   auto s=p.graph.add("Voice snapshot",Sound{*w},origin("v1 voice snapshot",state->voice,false));
   if(!s)return {};
   Instrument i;i.layers[0]={*s,true};
   auto n=p.graph.add("Voice instrument",i);if(!n)return {};voice=*n;
  }
  if(!state->performance.empty()||state->performanceActive){
   // A slot hint is not a captured patch dependency. Retain the complete
   // native snapshot, without silently linking it to the saved Voice.
   auto n=p.graph.add("Performance snapshot (unresolved)",Instrument{},
     origin("v1 performance snapshot",state->performance,true));
   if(!n)return {};performance=*n;
  }
  if(!state->multi.empty()||state->multiActive){
   // Multi assignment/channel mapping requires separate hardware evidence.
   auto n=p.graph.add("Multi snapshot (unresolved)",Arrangement{},
     origin("v1 multi snapshot",state->multi,true));
   if(!n)return {};multi=*n;
  }
  p.active=state->multiActive?multi:state->performanceActive?performance:voice;
  return p.valid()?std::optional<Project>{std::move(p)}:std::nullopt;
 }
};
inline std::optional<Project> preserveLegacyProject(std::span<const uint8_t> bytes){
 return Sy85LegacyAdapter{}.importLegacyState(bytes);
}
}
