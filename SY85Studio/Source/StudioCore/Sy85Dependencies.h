#pragma once
#include "AssetGraph.h"
#include "../MultiDependencies.h"
#include "../NativeVoice.h"
#include "../PerformanceVoiceNames.h"

namespace sy85::studio {
namespace dep=sy85::multi::dependencies;

// An import-scoped resolver. Addressed records are candidates from ONE immutable
// backup, not live hardware contents. Edit-buffer snapshots never alias slots.
class Sy85Dependencies {
 Graph& graph;
 const dep::Index& index;
 std::string scope;
 std::map<dep::Slot,Id> sounds,instruments;
 std::map<std::array<uint8_t,3>,Id> presetWaves;
 static std::string factoryHint(dep::Slot slot){
  for(const auto& item:sy85::patches::factory)if(item.performance==(slot.kind==dep::Kind::performance)&&
   item.drum==(slot.kind==dep::Kind::drum)&&item.bank==slot.bank&&item.program==slot.program)
    return std::string(" | Factory reference: ")+item.name;
  return {};
 }
 static Bytes copy(std::span<const uint8_t> b){return {b.begin(),b.end()};}
 Origin source(std::string locator,std::span<const uint8_t> b,bool unresolved)const{
  if(!scope.empty())locator=scope+" | "+locator;
  return {"SY85",std::move(locator),copy(b),unresolved};
 }
 static std::string name(std::span<const uint8_t> b,std::string fallback){
  auto n=dep::patchName(b);
  auto end=n.find_last_not_of(' ');
  return end==std::string::npos?fallback:n.substr(0,end+1);
 }
 Id add(std::string label,Asset a,Origin o={}){
  auto id=graph.add(std::move(label),std::move(a),std::move(o));
  if(!id)throw std::runtime_error("Asset graph limit or invalid dependency");
  return *id;
 }
 bool incomplete(Id root)const{
  for(auto id:graph.closure(root))if(graph.find(id)->origin.unresolved)return true;
  return false;
 }
 Id voiceSound(std::span<const uint8_t> raw,std::string locator,std::string fallback){
  // The accepted 240-byte alternate and drum layouts are intentionally opaque.
  if(!sy85::validSessionVoice(raw))
   return add(name(raw,std::move(fallback)),Sound{},source(locator+" | waveform layout not decoded",raw,true));
  const auto native=sy85::nativeVoice(raw).wave;
  const auto ref=sy85::waves::reference(raw);
  const std::array<uint8_t,3> key{native.bank,native.first,native.second};
  Id wave=none;
  if(ref.preset()&&ref.number>=1&&ref.number<=244){
   auto it=presetWaves.find(key);
   if(it!=presetWaves.end())wave=it->second;
   else {
    // Identity is deliberately conservative: exact reference bytes only,
    // not a ROM offset, SDS sample ID, nor a cross-ROM/TG500 match.
    wave=add("P"+waves::number(ref.number)+" "+std::string(waves::names[ref.number])+
     (ref.reverse()?" (reverse reference)":""),
     Waveform{},source("Preset waveform | PCM and sample zones unavailable",key,true));
    presetWaves.emplace(key,wave);
   }
  } else {
   wave=add("Native waveform (unresolved)",Waveform{},
    source("Unknown/card/internal waveform | bank flags "+std::to_string(ref.bankFlags)+
     ", number "+std::to_string(ref.number),key,true));
  }
  return add(name(raw,std::move(fallback)),Sound{wave},source(std::move(locator),raw,false));
 }
 // Uniqueness is based on exact distinct records in the existing index.
 // Ambiguous/missing slots share a placeholder only within this import.
 std::span<const uint8_t> candidate(dep::Slot slot,std::string& label)const{
  label=dep::slotName(slot);
  auto it=index.records.find(slot);
  if(it==index.records.end()){label+=" | Missing backup"+factoryHint(slot);return {};}
  if(it->second.size()!=1){
   label+=" | Ambiguous backup ("+std::to_string(it->second.size())+" distinct records)";return {};
  }
  label+=" | Archived candidate";return it->second.front();
 }
 Id slotSound(dep::Slot slot){
  if(auto it=sounds.find(slot);it!=sounds.end())return it->second;
  std::string label;
  auto raw=candidate(slot,label);
  auto id=raw.empty()?add(label,Sound{},source(label,{},true)):
    voiceSound(raw,label,dep::slotName(slot));
  sounds.emplace(slot,id);return id;
 }
 Id unresolvedSound(std::string location,std::span<const uint8_t> bytes){
  return add(location,Sound{},source(location,bytes,true));
 }
 Id opaqueInstrument(std::string label,std::span<const uint8_t> raw){
  return add(label,Instrument{},source(label,raw,true));
 }
 Id performance(std::span<const uint8_t> raw,std::string locator){
  if(!sy85::pf::layout(raw))return opaqueInstrument(locator+" | Unsupported or missing Performance layout",raw);
  using F=sy85::pf::Field;
  Instrument i;bool unresolved=false;
  for(int l=0;l<4;++l){
   const auto val=[&](F f){return sy85::pf::value(raw,l,f);};
   auto off=sy85::pf::layerOffset(l);
   // Only the known internal bank encoding is resolved. Factory/card
   // flags do not become internal addresses merely by masking bits.
   auto sound=sy85::pf::internalBank(raw,l)?
    slotSound({dep::Kind::voice,val(F::bank)-1,val(F::program)}):
    unresolvedSound("Unresolved layer "+std::string(1,char('A'+l))+" | bank bytes "+
     std::to_string(raw[off])+":"+std::to_string(raw[off+1])+", program "+std::to_string(val(F::program)+1)+
     (sy85::pf::factoryReferenceBank(raw,l)?factoryHint({dep::Kind::voice,sy85::pf::directoryBank(raw,l),val(F::program)}):std::string{}),
     raw.subspan(off,sy85::pf::layerStride));
   i.layers[l]={sound,val(F::enabled)!=0,uint8_t(val(F::noteLow)),uint8_t(val(F::noteHigh)),
    uint8_t(val(F::velLow)),uint8_t(val(F::velHigh))};
   unresolved|=incomplete(sound);
  }
  return add(name(raw,"Performance"),i,source(std::move(locator),raw,unresolved));
 }
 Id slotInstrument(dep::Slot slot){
  if(auto it=instruments.find(slot);it!=instruments.end())return it->second;
  Id id;
  if(slot.kind==dep::Kind::performance){
   std::string label;
   auto raw=candidate(slot,label);
   id=performance(raw,label);
  }else{
   auto s=slotSound(slot);
   Instrument i;i.layers[0]={s,true};
   std::string label;candidate(slot,label);
   id=add(graph.find(s)->name,i,source("Single-sound instrument | "+label,{},incomplete(s)));
  }
  instruments.emplace(slot,id);return id;
 }
public:
 Sy85Dependencies(Graph& g,const dep::Index& i,std::string sourceScope={}):graph(g),index(i),scope(std::move(sourceScope)){}
 // Import one explicit library record. The bank-local index may resolve a
 // unique address; an ambiguous address remains a separate selectable raw
 // candidate and is never used implicitly for another Performance's layer.
 Id importLibraryPatch(std::span<const uint8_t> raw){
  auto slot=dep::address(raw);
  std::string locator="Unaddressed library record";
  if(slot){
   const auto it=index.records.find(*slot);
   if(it!=index.records.end()&&it->second.size()==1&&
      std::equal(it->second.front().begin(),it->second.front().end(),raw.begin(),raw.end()))
    return slotInstrument(*slot);
   locator=dep::slotName(*slot)+" | Ambiguous address, explicit record only";
  }
  if((slot&&slot->kind==dep::Kind::performance)||sy85::pf::layout(raw))
   return performance(raw,locator);
  auto s=voiceSound(raw,locator,"Voice");
  Instrument i;i.layers[0]={s,true};
  return add(graph.find(s)->name,i,source("Single-sound instrument | "+locator,{},incomplete(s)));
 }
 Id importVoice(std::span<const uint8_t> raw){
  auto sound=voiceSound(raw,"v1 Voice snapshot | not an addressed backup","Voice");
  Instrument i;i.layers[0]={sound,true};
  return add(graph.find(sound)->name,i,source("v1 Voice instrument",{},incomplete(sound)));
 }
 Id importPerformance(std::span<const uint8_t> raw){
  return performance(raw,"v1 Performance snapshot | not an addressed backup");
 }
 Id importMulti(std::span<const uint8_t> raw){
  if(!sy85::multi::valid(raw))
   return add("Multi snapshot (unresolved)",Arrangement{},source("Missing or unsupported Multi layout",raw,true));
  using F=sy85::multi::Field;
  Arrangement a;bool unresolved=false;
  for(int p=0;p<sy85::multi::parts;++p){
   const auto val=[&](F f){return sy85::multi::value(raw,p,f);};
   int bank=val(F::bank),program=val(F::program);
   bool perf=val(F::performance)!=0;
   Id id;
   if(!sy85::multi::isInternal(raw,p)||(perf&&bank>1)){
    auto off=sy85::multi::offset(p,0);
    id=opaqueInstrument("Unsupported part "+std::to_string(p+1)+" | bank bits "+
      std::to_string(sy85::multi::wire(raw,p,0)&15)+", program "+std::to_string(program+1),
      raw.subspan(off,sy85::multi::stride));
   }else{
    id=slotInstrument({perf?dep::Kind::performance:program==63?dep::Kind::drum:dep::Kind::voice,bank,program});
   }
   // Part number is the existing editor's nominal channel label, not
   // newly established MIDI receive-channel authority.
   a.tracks[p]={id,val(F::enabled)!=0,uint8_t(p+1),uint8_t(val(F::volume))};
   unresolved|=incomplete(id);
  }
  return add("Song "+std::to_string(raw[31]+1)+" | "+name(raw,"Multi"),a,
    source("v1 Multi snapshot | part/channel labels are nominal",raw,unresolved));
 }
};
}
