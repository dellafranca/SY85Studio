#pragma once
#include "DeviceAdapter.h"
#include "../BridgeState.h"
#include "Sy85Dependencies.h"

namespace sy85::studio {
// SY85 v1 migration from immutable local bytes, never a librarian read/write.
class Sy85LegacyAdapter final:public DeviceAdapter {
public:
 std::string_view profile()const noexcept override{return "SY85";}
 std::optional<Project> importLegacyState(std::span<const uint8_t> bytes)const override{
  auto state=sy85::decodeProjectState(bytes);
  if(!state)return {};
  auto index=dep::index(state->multiBackup);if(!index)return {};
  Project p;p.originalV1=Bytes(bytes.begin(),bytes.end());
  try {
   Sy85Dependencies resolver(p.graph,*index);
   Id voice=none,performance=none,multi=none;
   if(!state->voice.empty())voice=resolver.importVoice(state->voice);
   if(!state->performance.empty()||state->performanceActive)
    performance=resolver.importPerformance(state->performance);
   if(!state->multi.empty()||state->multiActive)multi=resolver.importMulti(state->multi);
   p.active=state->multiActive?multi:state->performanceActive?performance:voice;
   return p.valid()?std::optional<Project>{std::move(p)}:std::nullopt;
  }catch(const std::exception&){return {};}
 }
};
inline std::optional<Project> preserveLegacyProject(std::span<const uint8_t> bytes){
 return Sy85LegacyAdapter{}.importLegacyState(bytes);
}
}
