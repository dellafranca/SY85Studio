#pragma once
#include "PerformanceParameters.h"
#include "TrackParameters.h"
#include "../StoredPatchRead.h"

namespace sy85::studio {
namespace dep=sy85::multi::dependencies;
// Resolve only the selected, supported internal address from native wire
// data. Never parse a factory name, alias, or cached Voice root as a slot.
inline std::optional<dep::Slot> selectedStoredPatch(const HierarchyView& view,bool instrument){
 const auto b=view.branch();const auto s=view.selection();
 using MF=sy85::multi::Field;using PF=sy85::pf::Field;
 const Bytes* pf=nullptr;
 if(b.track&&s.track>=0&&s.track<16&&nativeMultiRoot(view)){
  auto* raw=trackMixSource(view.project().graph,b.root);
  if(!raw||!sy85::multi::assignmentSupported(*raw,s.track))return {};
  const auto val=[&](MF f){return sy85::multi::value(*raw,s.track,f);};
  const dep::Slot slot{val(MF::performance)?dep::Kind::performance:dep::Kind::voice,val(MF::bank),val(MF::program)};
  if(!dep::readableSlot(slot))return {};
  if(slot.kind==dep::Kind::voice)return !instrument&&s.layer==0&&b.sound?std::optional<dep::Slot>(slot):std::nullopt;
  if(instrument)return slot;
  pf=performanceMixSource(view.project().graph,b.instrument);
  // An archived Performance is not the native edit buffer. Its addressed
  // identity must match the track reference before using its layers.
  if(!pf||dep::address(*pf)!=slot)return {};
 }else if(nativePerformanceRoot(view)&&!instrument){
  pf=performanceMixSource(view.project().graph,b.instrument);
 }
 if(!pf||s.layer<0||s.layer>=4||!b.sound||!sy85::pf::internalBank(*pf,s.layer))return {};
 const dep::Slot slot{dep::Kind::voice,sy85::pf::value(*pf,s.layer,PF::bank)-1,sy85::pf::value(*pf,s.layer,PF::program)};
 return dep::readableSlot(slot)?std::optional<dep::Slot>(slot):std::nullopt;
}
struct StoredReadStatus{
 bool offered=false,enabled=false,pending=false;
 std::string message;
};
}
