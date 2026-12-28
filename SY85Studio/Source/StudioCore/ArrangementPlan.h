#pragma once
#include "LegacyProject.h"
#include <sstream>

namespace sy85::studio {
// Documented design limits, not a firmware handshake or live memory report.
// SY85 Owner's Manual pp. 148, 264, 319; TG500 deliberately unqualified.
enum class TargetDevice {sy85,tg500};
struct DeviceCapabilities {
 std::string_view name;
 unsigned parts=0,layersPerPerformance=0,nominalPolyphony=0,effectsUnits=0;
 unsigned voiceSlots=0,performanceSlots=0;
};
inline constexpr DeviceCapabilities capabilities(TargetDevice target){
 return target==TargetDevice::sy85?DeviceCapabilities{"SY85",16,4,30,2,256,128}:
  DeviceCapabilities{"TG500"};
}
enum class AllocationStatus {disabled,archivedNative,referenceOnly,needsMapping,unsupportedAssignment,channelConflict,unsupportedDevice};
struct AllocationRow {
 size_t track=0; // zero-based logical index
 uint8_t channel=0,volume=0;
 std::optional<unsigned> part; // one-based; no part when allocation conflicts
 Id instrument=none;
 std::string name;
 AllocationStatus status=AllocationStatus::disabled;
 std::optional<dep::Slot> native;
 std::optional<unsigned> enabledLayers;
 std::vector<std::string> notes;
};
struct ArrangementPlan {
 TargetDevice target=TargetDevice::sy85;
 std::vector<AllocationRow> rows;
 unsigned enabledTracks=0,allocatedParts=0,archivedAssignments=0;
 bool allArchived()const{
  return enabledTracks!=0&&enabledTracks==allocatedParts&&enabledTracks==archivedAssignments;
 }
};
namespace allocation_detail {
inline bool sameClosure(const Graph& a,const Graph& b,Id id){
 if(!a.find(id)||!b.find(id))return false;
 const auto ac=a.closure(id),bc=b.closure(id);
 if(ac!=bc)return false;
 for(auto member:ac)if(*a.find(member)!=*b.find(member))return false;
 return true;
}
inline std::optional<dep::Slot> nativeSlot(std::span<const uint8_t> mu,int part){
 if(!multi::assignmentSupported(mu,part))return {};
 using F=multi::Field;
 auto v=[&](F f){return multi::value(mu,part,f);};
 const auto type=v(F::performance)?dep::Kind::performance:v(F::program)==63?dep::Kind::drum:dep::Kind::voice;
 return dep::Slot{type,v(F::bank),v(F::program)};
}
inline std::span<const uint8_t> uniqueRecord(const dep::Index& index,dep::Slot slot,std::vector<std::string>& notes){
 const auto it=index.records.find(slot);
 if(it==index.records.end()){notes.push_back(dep::slotName(slot)+": missing archived patch");return {};}
 if(it->second.size()!=1){notes.push_back(dep::slotName(slot)+": ambiguous archived patch");return {};}
 return it->second.front();
}
inline bool knownVoice(std::span<const uint8_t> raw,std::vector<std::string>& notes,std::string label){
 if(!validSessionVoice(raw)){notes.push_back(label+": alternate/opaque Voice layout; not validated");return false;}
 const auto ref=waves::reference(raw);
 if(!ref.preset()||ref.number<1||ref.number>244){
  notes.push_back(label+": waveform memory or unknown reference needs hardware verification");return false;
 }
 return true; // native preset reference; does not decode or require PCM
}
inline bool qualify(const dep::Index& index,dep::Slot slot,AllocationRow& row){
 auto raw=uniqueRecord(index,slot,row.notes);
 if(raw.empty()){
  if(slot.kind==dep::Kind::voice)row.enabledLayers=1;
  else row.enabledLayers.reset();
  return false;
 }
 if(slot.kind==dep::Kind::drum){
  row.enabledLayers.reset();
  row.notes.push_back("Drum assignment retained; native drum layout and voice cost are not decoded");
  return false;
 }
 if(slot.kind==dep::Kind::voice){
  row.enabledLayers=1;
  return knownVoice(raw,row.notes,dep::slotName(slot));
 }
 if(!pf::layout(raw)){
  row.enabledLayers.reset();row.notes.push_back("Performance layout not validated");return false;
 }
 unsigned layers=0;
 bool known=true;
 using F=pf::Field;
 for(int l=0;l<4;++l){
  if(!pf::value(raw,l,F::enabled))continue;
  ++layers;
  if(!pf::internalBank(raw,l)){
   row.notes.push_back("Layer "+std::string(1,char('A'+l))+": external/unknown Voice bank");known=false;continue;
  }
  const dep::Slot voice{dep::Kind::voice,pf::value(raw,l,F::bank)-1,pf::value(raw,l,F::program)};
  auto v=uniqueRecord(index,voice,row.notes);
  if(v.empty()||!knownVoice(v,row.notes,"Layer "+std::string(1,char('A'+l))))known=false;
 }
 row.enabledLayers=layers;
 if(!layers){row.notes.push_back("Performance has no enabled layers");known=false;}
 return known;
}
}
// Plan only: no SysEx, write commands, slots allocated in memory, or hardware
// transport. An exact candidate requires the *unchanged* imported instrument
// and descendants plus original MU address evidence. Origin hints alone do
// not constitute a native slot or permission to use it.
inline std::optional<ArrangementPlan> planArrangement(const Project& project,Id arrangement,TargetDevice target=TargetDevice::sy85){
 if(!project.valid())return {};
 const auto* a=project.graph.get<Arrangement>(arrangement);
 if(!a)return {};
 ArrangementPlan result;result.target=target;
 const auto caps=capabilities(target);
 std::array<unsigned,17> channelUse{};
 for(const auto& t:a->tracks)if(t.enabled){++result.enabledTracks;++channelUse[t.channel];}
 std::optional<sy85::ProjectState> source;
 std::optional<Project> original;
 const Arrangement* originalArrangement=nullptr;
 std::optional<dep::Index> archive;
 if(target==TargetDevice::sy85&&project.originalV1){
  source=decodeProjectState(*project.originalV1);
  if(source&&multi::valid(source->multi)){
   original=preserveLegacyProject(*project.originalV1);
   archive=dep::index(source->multiBackup);
   if(original&&archive)for(const auto& [id,node]:original->graph.nodes())
    if(node.kind()==Kind::arrangement&&node.origin.native==source->multi){
     originalArrangement=original->graph.get<Arrangement>(id);break;
    }
  }
 }
 for(size_t i=0;i<a->tracks.size();++i){
  const auto& t=a->tracks[i];
  AllocationRow r;r.track=i;r.channel=t.channel;r.volume=t.volume;r.instrument=t.instrument;
  const auto* n=project.graph.find(t.instrument);
  const auto* inst=project.graph.get<Instrument>(t.instrument);
  if(n)r.name=n->name;
  if(inst&&(!n->origin.unresolved||std::any_of(inst->layers.begin(),inst->layers.end(),[](const auto& l){return l.sound!=none;})))
   r.enabledLayers=unsigned(std::count_if(inst->layers.begin(),inst->layers.end(),[](const auto& l){return l.enabled;}));
  if(!t.enabled){result.rows.push_back(std::move(r));continue;}
  if(!caps.parts){
   r.status=AllocationStatus::unsupportedDevice;r.notes.push_back("No qualified device profile");
  }else if(t.channel>caps.parts||channelUse[t.channel]>1){
   r.status=AllocationStatus::channelConflict;
   r.notes.push_back("One native part per MIDI channel; no silent merge or reroute");
  }else {
   r.part=t.channel;++result.allocatedParts;
   int originalPart=-1;
   if(originalArrangement&&allocation_detail::sameClosure(project.graph,original->graph,t.instrument)){
    for(int p=0;p<multi::parts;++p)if(originalArrangement->tracks[p].instrument==t.instrument){
     originalPart=p;break;
    }
   }
   if(originalPart<0){
    r.status=AllocationStatus::needsMapping;
    r.notes.push_back("No unchanged imported native assignment; explicit patch/slot mapping required");
    if(r.enabledLayers&&*r.enabledLayers>1)r.notes.push_back("Layered Instrument needs a native Performance; not flattened into parts");
   }else {
    r.native=allocation_detail::nativeSlot(source->multi,originalPart);
    if(!r.native){
     r.status=AllocationStatus::unsupportedAssignment;
     r.notes.push_back("External or unsupported native assignment retained without reinterpretation");
    }else {
     if(allocation_detail::nativeSlot(source->multi,int(t.channel)-1)!=r.native)
      r.notes.push_back("Destination part differs from saved native assignment; review before any future mixer change");
     if(allocation_detail::qualify(*archive,*r.native,r)){
      r.status=AllocationStatus::archivedNative;++result.archivedAssignments;
      r.notes.push_back("Unchanged native address and unique archived candidate; live readback still required");
     }else r.status=AllocationStatus::referenceOnly;
    }
   }
  }
  result.rows.push_back(std::move(r));
 }
 return result;
}
inline const char* allocationStatusName(AllocationStatus status){
 switch(status){
 case AllocationStatus::disabled:return "OFF";
 case AllocationStatus::archivedNative:return "archived native candidate";
 case AllocationStatus::referenceOnly:return "native address only (incomplete)";
 case AllocationStatus::needsMapping:return "mapping required";
 case AllocationStatus::unsupportedAssignment:return "unsupported assignment";
 case AllocationStatus::channelConflict:return "channel conflict";
 case AllocationStatus::unsupportedDevice:return "unsupported device profile";
 }
 return "unknown";
}
inline std::string arrangementPlanText(const ArrangementPlan& plan){
 const auto caps=capabilities(plan.target);
 std::ostringstream out;
 out<<"SY85 Studio | "<<caps.name<<" arrangement allocation preview\n"
    <<"OFFLINE ONLY — no MIDI sent, no hardware writes, no write authority.\n\n";
 if(caps.parts){
  out<<"Device limits (documented, not measured): "<<caps.parts<<" parts, up to "<<caps.layersPerPerformance
     <<" layers per Performance, "<<caps.nominalPolyphony<<"-note nominal polyphony, "<<caps.effectsUnits
     <<" shared DSP units.\nInternal memory: "<<caps.voiceSlots<<" Voice/Drum and "<<caps.performanceSlots<<" Performance slots.\n"
     <<"Each native part uses its matching MIDI channel. Performance layers do not consume separate parts.\n"
     <<"Actual polyphony, shared FX compatibility, sample RAM and slot contents must be verified; no capacity guarantee.\n";
 }else out<<"Device capabilities and wire format are not qualified. No allocation proposed.\n";
 out<<"\nEnabled tracks: "<<plan.enabledTracks<<" | Proposed distinct parts: "<<plan.allocatedParts
    <<" | Archived native candidates: "<<plan.archivedAssignments<<"\n";
 out<<(plan.allArchived()?"All enabled tracks have archived candidates; hardware readback remains mandatory.":"Not fully mapped; review the rows below before any hardware work.")<<"\n\n";
 for(const auto& row:plan.rows){
  out<<"Track "<<row.track+1<<" | MIDI CH "<<unsigned(row.channel)<<" | ";
  if(row.part)out<<"Part "<<*row.part<<" | ";
  out<<allocationStatusName(row.status);
  if(!row.name.empty())out<<" | "<<row.name;
  out<<" | level "<<unsigned(row.volume);
  if(row.native)out<<" | "<<dep::slotName(*row.native);
  if(row.enabledLayers)out<<" | enabled layer slots "<<*row.enabledLayers;
  else if(row.status!=AllocationStatus::disabled)out<<" | layer cost unknown";
  out<<"\n";
  for(const auto& note:row.notes)out<<"  - "<<note<<"\n";
 }
 return out.str();
}
}
