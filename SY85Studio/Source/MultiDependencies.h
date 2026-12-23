#pragma once
#include "Multi.h"
#include "BankLabels.h"
#include "Performance.h"
#include "SessionVoice.h"
#include "WaveformCatalog.h"
#include <sstream>
#include <map>
#include <compare>

namespace sy85::multi::dependencies {
// User-owned, memory-addressed patch backup only. No samples, Song, System,
// edit-buffer or sequencer data can enter this archive. It is never a TX source.
inline constexpr size_t maxArchiveBytes=512*1024,maxRecords=1024,maxRecordBytes=4096;
enum class Kind {voice,drum,performance};
struct Slot {
 Kind kind; int bank,program;
 auto operator<=>(const Slot&)const=default;
};
inline std::optional<Slot> address(std::span<const uint8_t> b){
 if(b.size()<34||b.size()>maxRecordBytes||b[2]>15||b[30]%3!=0||b[30]>9||b[31]>63)return {};
 auto f=decode(b);if(f.size()!=1||!f[0].count||!f[0].checksum)return {};
 const int bank=b[30]/3,program=b[31];
 if(f[0].kind=="PF"&&bank<2&&pf::validRaw(b))return Slot{Kind::performance,bank,program};
 if(f[0].kind=="VC"&&program<63&&(b.size()==239||b.size()==240))return Slot{Kind::voice,bank,program};
 if(f[0].kind=="DR"&&program==63)return Slot{Kind::drum,bank,program};
 return {};
}
struct Index {
 std::map<Slot,std::vector<std::span<const uint8_t>>> records;
 size_t count=0;
};
// Index borrows a caller-owned immutable archive. Identical records are
// deduplicated for lookup, but all original bytes remain in the project.
inline std::optional<Index> index(std::span<const uint8_t> archive){
 if(archive.size()>maxArchiveBytes)return {};
 Index out;
 try{
  for(size_t i=0;i<archive.size();){
   if(archive[i]!=0xf0||out.count>=maxRecords)return {};
   auto end=std::find(archive.begin()+i+1,archive.end(),uint8_t(0xf7));
   if(end==archive.end())return {};
   auto frame=archive.subspan(i,size_t(end-(archive.begin()+i))+1);
   auto slot=address(frame);if(!slot)return {};
   auto& candidates=out.records[*slot];
   if(std::none_of(candidates.begin(),candidates.end(),[&](auto x){return std::equal(x.begin(),x.end(),frame.begin(),frame.end());}))candidates.push_back(frame);
   ++out.count;i+=frame.size();
  }
 }catch(...){return {};}
 return out;
}
inline bool validArchive(std::span<const uint8_t> b){return index(b).has_value();}
struct Imported {Bytes archive;size_t records=0,systemSkipped=0;};
// UTILITY / SYNTH ALL includes one System dump. Import only the exact
// memory-addressed patch records; System is explicitly discarded and can
// never be exported with the embedded backup. Malformed input is atomic.
inline std::optional<Imported> importBackup(std::span<const uint8_t> input){
 if(input.empty()||input.size()>maxArchiveBytes)return {};
 Imported out;
 try{
  size_t count=0;
  for(size_t pos=0;pos<input.size();){
   if(input[pos]!=0xf0||++count>maxRecords)return {};
   auto end=std::find(input.begin()+pos+1,input.end(),uint8_t(0xf7));
   if(end==input.end())return {};
   auto b=input.subspan(pos,size_t(end-(input.begin()+pos))+1);
   if(b.size()<34||b.size()>maxRecordBytes||b[2]>15)return {};
   auto f=decode(b);if(f.size()!=1||!f[0].count||!f[0].checksum)return {};
   if(address(b)){out.archive.insert(out.archive.end(),b.begin(),b.end());++out.records;}
   else if(f[0].kind=="SY"&&b[30]==0&&b[31]==0)++out.systemSkipped;
   else return {};
   pos+=b.size();
  }
 }catch(...){return {};}
 if(!out.records)return {};
 return out;
}
inline std::string slotName(Slot s){
 return std::string(s.kind==Kind::performance?ui::performanceBankLabel(s.bank):s.kind==Kind::drum?"Drum voice ":"Voice ")+
 (s.kind==Kind::performance?"":ui::voiceBankLabel(s.bank))+" "+char('A'+s.program/8)+std::to_string(s.program%8+1);
}
inline std::string patchName(std::span<const uint8_t> b){
 if(b.size()<=113)return {};
 std::string name(b.begin()+105,b.begin()+113);
 for(auto& c:name)if(c<32||c>126)c=' ';
 return name;
}
struct Report {std::string text;int references=0,covered=0,missing=0,ambiguous=0,unresolved=0;};
inline Report report(std::span<const uint8_t> raw,std::span<const uint8_t> archive){
 Report result;std::ostringstream out;
 out<<"SY85 Studio - Multi dependency report\n";
 out<<"Archive candidates are NOT verified against current hardware contents.\n"
      "No patch, Song or sample data is sent by this report.\n"
      "Disabled parts/layers are included for later enablement.\n\n";
 auto idx=index(archive);
 if(!valid(raw)||!idx){result.text=out.str()+"No valid Multi or patch backup.\n";return result;}
 out<<"Song "<<int(raw[31])+1<<"  "<<patchName(raw)<<"\n"
    <<"Addressed backup records: "<<idx->count<<"\n\n";
 auto lookup=[&](Slot s)->std::span<const uint8_t>{
  ++result.references;out<<slotName(s);
  auto it=idx->records.find(s);
  if(it==idx->records.end()){++result.missing;out<<" - MISSING backup\n";return {};}
  if(it->second.size()!=1){++result.ambiguous;out<<" - AMBIGUOUS ("<<it->second.size()<<" distinct backups)\n";return {};}
  ++result.covered;auto b=it->second.front();out<<" - archived candidate: "<<patchName(b)<<"\n";return b;
 };
 auto voiceWave=[&](std::span<const uint8_t> b){
  if(b.empty())return;
  if(b.size()!=239){++result.unresolved;out<<"    Alternate 240-byte Voice archived exactly; waveform dependency not decoded.\n";return;}
  const auto w=waves::reference(b);
  if(!w.preset()||w.number<1||w.number>244){++result.unresolved;out<<"    Wave dependency unresolved: bank flags "<<w.bankFlags<<", number "<<w.number<<" (PCM not archived)\n";}
  else out<<"    Preset waveform P"<<waves::number(w.number)<<" "<<waves::names[w.number]<<" (SY85 hardware)\n";
 };
 for(int p=0;p<parts;++p){
  out<<"CH "<<p+1<<(value(raw,p,Field::enabled)?" [ON] ":" [OFF] ");
  int bank=value(raw,p,Field::bank),program=value(raw,p,Field::program);
  bool perf=value(raw,p,Field::performance);
  if(!isInternal(raw,p)||(perf&&bank>1)){
   ++result.unresolved;out<<"Unsupported/external address: bank bits "<<(wire(raw,p,0)&15)<<", program "<<program+1<<" - check hardware/card\n";continue;
  }
  auto b=lookup({perf?Kind::performance:program==63?Kind::drum:Kind::voice,bank,program});
  if(!perf){if(program==63){++result.unresolved;out<<"    Drum key wave dependencies not decoded; retain original waveform/card data.\n";}else voiceWave(b);continue;}
  if(b.empty()||!pf::layout(b)){++result.unresolved;out<<"    Performance layer references unavailable until supported unique backup is imported.\n";continue;}
  for(int l=0;l<4;++l){
   out<<"    Layer "<<char('A'+l)<<(pf::value(b,l,pf::Field::enabled)?" [ON] ":" [OFF] ");
   if(!pf::internalBank(b,l)){++result.unresolved;auto i=pf::layerOffset(l);out<<"Unresolved bank bytes "<<int(b[i])<<":"<<int(b[i+1])<<" - check hardware/card\n";continue;}
   voiceWave(lookup({Kind::voice,pf::value(b,l,pf::Field::bank)-1,pf::value(b,l,pf::Field::program)}));
  }
 }
 out<<"\nReferences with an archive candidate: "<<result.covered<<"/"<<result.references
    <<"; missing: "<<result.missing<<"; ambiguous: "<<result.ambiguous
    <<"; additional unresolved dependencies: "<<result.unresolved<<".\n"
    <<"Restore/verify user patches in their original slots separately before applying the mixer.\n"
    <<"This archive contains no PCM, Song sequences or shared Song effects restore.\n";
 result.text=out.str();return result;
}
}
