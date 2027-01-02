#pragma once
#include "SoundParameters.h"
#include "PerformanceParameters.h"
#include "ProjectCodec.h"
#include "../BridgeState.h"
#include "GraphLibrary.h"
#include "WorkspaceNavigation.h"
#include "../SongCatalog.h"

namespace sy85::studio {
enum class BrowserKind { native, arrangements, instruments, voices, waves, samples };
struct BrowserChoice {
 Id asset=none;
 int bank=-1,entry=-1,wave=0;
 std::string name,detail;
 bool current=false;
 int song=-1;
 bool operator==(const BrowserChoice&)const=default;
};
struct BrowserContext {
 BrowserKind kind=BrowserKind::native;
 Id root=none,target=none;
 HierarchySelection selection;
 std::string title,notice;
 std::vector<BrowserChoice> choices;
 bool draft=false,busy=false,audition=false;
 bool operator==(const BrowserContext&)const=default;
};
inline BrowserKind browserKind(const HierarchyView& view,bool draft){
 const auto f=view.selection().focus;
 if(f==Focus::root)return draft?(view.tracks()?BrowserKind::arrangements:BrowserKind::instruments):BrowserKind::native;
 if(f==Focus::track||(f==Focus::instrument&&view.tracks()))return BrowserKind::instruments;
 if(f==Focus::layer)return BrowserKind::voices;
 if(f==Focus::sound||f==Focus::waveform)return BrowserKind::waves;
 if(f==Focus::sample)return BrowserKind::samples;
 return draft?BrowserKind::instruments:BrowserKind::native;
}
inline bool browserVoice(const sy85::library::Entry& e){return e.kind=="Voice"&&e.editable&&sy85::validSessionVoice(e.raw)&&e.raw[2]<16;}
inline bool browserPerformance(const sy85::library::Entry& e){return e.kind=="Performance"&&e.editable&&sy85::pf::layout(e.raw)&&e.raw[2]<16;}
inline std::vector<sy85::library::Bank> browserBanks(const Project& p,const sy85::library::Collection& library){
 auto banks=library.banks();
 if(p.originalV1)if(auto old=sy85::decodeProjectState(*p.originalV1))if(auto index=dep::index(old->multiBackup)){
  sy85::library::Bank bank{"Attached patch backup",{}};
  for(const auto& [slot,records]:index->records)for(const auto& raw:records){
   try{auto entry=sy85::library::inspect(raw);if(dep::address(raw))bank.entries.push_back(std::move(entry));}catch(const std::exception&){}
  }
  if(!bank.entries.empty())banks.push_back(std::move(bank));
 }
 return banks;
}
// Presentation identity only: never merge graph IDs or discard history. A
// different Voice parameter, waveform or Performance layer remains a choice.
inline Bytes browserVoiceKey(std::span<const uint8_t> raw){
 if(!sy85::validSessionVoice(raw))return {};
 auto b=sy85::editVoice(raw,raw[211]);return b;
}
inline void browserKeyAppend(Bytes& key,std::span<const uint8_t> bytes){
 const auto n=uint32_t(bytes.size());for(int i=0;i<4;++i)key.push_back(uint8_t(n>>(8*i)));
 key.insert(key.end(),bytes.begin(),bytes.end());
}
inline Bytes browserAssetKey(const Graph& graph,Id id){
 const auto* n=graph.find(id);if(!n)return {};
 if(n->kind()==Kind::sound){
  const auto* raw=soundParameterSource(graph,id);
  return raw?browserVoiceKey(*raw):Bytes{};
 }
 const auto* instrument=graph.get<Instrument>(id);if(!instrument)return {};
 if(!performanceMixSource(graph,id)){
  if(instrument->layers[0]!=Layer{instrument->layers[0].sound,true}||
     std::any_of(instrument->layers.begin()+1,instrument->layers.end(),[](const Layer& l){return l!=Layer{};}))return {};
  return browserAssetKey(graph,instrument->layers[0].sound);
 }
 Bytes key=pf::editBuffer(n->origin.native);
 for(const auto& l:instrument->layers){
  key.insert(key.end(),{uint8_t(l.enabled),l.low,l.high,l.velocityLow,l.velocityHigh});
  auto voice=browserAssetKey(graph,l.sound);
  if(voice.empty()&&l.sound){
   // Only collapse identical opaque references, not arbitrary same-name assets.
   const auto* child=graph.find(l.sound);if(!child)return {};
   browserKeyAppend(voice,child->origin.native);
   auto locator=child->origin.locator;
   if(child->origin.unresolved&&child->origin.profile=="SY85"&&(child->origin.locator.find("Missing backup")!=std::string::npos||!child->origin.native.empty())){
    const auto marker=locator.rfind(" | Voice ");
    if(marker!=std::string::npos)locator=locator.substr(marker+3);
    const auto unresolved=locator.rfind(" | Unresolved layer ");
    if(unresolved!=std::string::npos)locator=locator.substr(unresolved+3);
   }
   browserKeyAppend(voice,Bytes(locator.begin(),locator.end()));
  }else if(l.sound){
   // The stored address matters for a Performance's dependency preflight.
   const auto* child=graph.find(l.sound);browserKeyAppend(voice,child->origin.native);
  }
  browserKeyAppend(key,voice);
 }
 return key;
}
inline int browserSongSlot(const Node& n){
 return n.kind()==Kind::arrangement&&n.origin.profile=="SY85"&&multi::valid(n.origin.native)?n.origin.native[31]:-1;
}
inline std::string browserSongName(const Bytes& raw){
 auto name=dep::patchName(raw);auto end=name.find_last_not_of(' ');
 name=end==std::string::npos?"InitSong":name.substr(0,end+1);
 return "Song "+std::to_string(raw[31]+1)+" | "+name;
}
inline BrowserContext contextBrowser(const HierarchyView& view,bool draft,bool busy,const std::vector<sy85::library::Bank>& banks,const multi::SongSnapshots& songs={},bool includeChoices=true){
 BrowserContext out;
 out.kind=browserKind(view,draft);out.root=view.project().active;out.selection=view.selection();out.draft=draft;out.busy=busy;
 auto b=view.branch();
 const auto& graph=view.project().graph;
 out.notice="Select to assign and preview. Project and imported patches; import a bank for more sounds.";
 switch(out.kind){
 case BrowserKind::native:return out;
 case BrowserKind::arrangements:out.title="Arrangements";out.target=b.root;break;
 case BrowserKind::instruments:out.title=b.track?"Instruments for track "+std::to_string(out.selection.track+1):"Instruments";out.target=b.instrument;break;
 case BrowserKind::voices:out.title="Voices for layer "+std::string(1,char('A'+std::max(0,out.selection.layer)));out.target=b.sound;break;
 case BrowserKind::waves:{
  out.title="Waveforms for "+view.name(b.sound,"Sound");out.target=b.waveform;
  if(!includeChoices)return out;
  const auto* raw=soundParameterSource(graph,b.sound);
  if(!raw||!waves::reference(*raw).preset()||waves::reference(*raw).number>244){out.notice="A supported normal Voice with a preset waveform is required.";return out;}
  for(int i=1;i<=244;++i)out.choices.push_back({none,-1,-1,i,"P"+waves::number(i)+" "+std::string(waves::names[i]),std::string(waves::category(i)),waves::reference(*raw).number==i});
  return out;
 }
 case BrowserKind::samples:{
  out.title="Samples";out.target=b.sample;out.notice="Preset ROM sample data stays in the synth. Local sample mapping is not available here.";
  return out;
 }
 }
 if(!includeChoices)return out;
 const bool root=out.selection.focus==Focus::root||(!b.track&&out.kind==BrowserKind::instruments);
 const auto k=out.kind==BrowserKind::arrangements?Kind::arrangement:out.kind==BrowserKind::instruments?Kind::instrument:Kind::sound;
 const auto rootChoices=root?workspaceRoots(view.project()):std::vector<WorkspaceRoot>{};
 std::map<Bytes,size_t> identities;
 std::set<int> representedSongs;
 auto append=[&](BrowserChoice c,Bytes key={}){
  if(!key.empty()){
   browserKeyAppend(key,Bytes(c.name.begin(),c.name.end()));
   auto [it,inserted]=identities.emplace(std::move(key),out.choices.size());
   if(!inserted){if(c.current)out.choices[it->second]=std::move(c);return;}
  }
  out.choices.push_back(std::move(c));
 };
 for(const auto& [id,n]:graph.nodes()){
  if(n.kind()!=k)continue;
  if(root){
   const auto& roots=rootChoices;
   if(std::none_of(roots.begin(),roots.end(),[&](const auto& r){return r.id==id;}))continue;
  }
  if(id!=out.target&&(k==Kind::sound?!soundParameterSource(graph,id):k==Kind::instrument&&!performanceMixSource(graph,id)&&
       !soundParameterSource(graph,graph.get<Instrument>(id)->layers[0].sound)))continue;
  if(auto slot=browserSongSlot(n);slot>=0)representedSongs.insert(slot);
  append({id,-1,-1,0,n.name,k==Kind::instrument?(performanceMixSource(graph,id)?"Performance | Project":"Voice instrument | Project"):"Project",id==out.target},browserAssetKey(graph,id));
 }
 if(root){
  if(k==Kind::arrangement){
   for(int slot=0;slot<multi::songs;++slot)if(!representedSongs.contains(slot)){
    if(multi::SongCatalog::nameFrame(songs[slot])&&songs[slot][31]==slot)
     out.choices.push_back({none,-1,-1,0,browserSongName(songs[slot]),multi::valid(songs[slot])?"SY85 Song | Read and select":"SY85 snapshot | Mixer format unsupported",false,slot});
    else out.choices.push_back({none,-1,-1,0,"Song "+std::to_string(slot+1)+" | Not read","SY85 Song | Read and select",false,slot});
   }
   std::stable_sort(out.choices.begin(),out.choices.end(),[&](const auto& a,const auto& b){
    auto slot=[&](const auto& c){auto* n=graph.find(c.asset);return c.song>=0?c.song:n?browserSongSlot(*n):-1;};
    return slot(a)<slot(b);
   });
   out.notice="Choose a Song. Connected hardware follows verified selection; local edits are retained.";
  }else out.notice="Choose a saved project root.";
  return out;
 }
 if(k==Kind::instrument||k==Kind::sound)for(size_t i=0;i<banks.size();++i){
  // Resolve Performance identities against their own bank, never another
  // backup's addresses. Reuse the resolver for this bank's matching rows.
  dep::Index index;std::set<Bytes> seen;Graph temporary;
  if(k==Kind::instrument)for(const auto& e:banks[i].entries)
   if(auto slot=dep::address(e.raw);slot&&seen.insert(e.raw).second){index.records[*slot].push_back(e.raw);++index.count;}
  Sy85Dependencies resolver(temporary,index,"Library bank: "+banks[i].name);
  std::set<Bytes> seenPerformances;
  for(size_t j=0;j<banks[i].entries.size();++j){
   const auto& e=banks[i].entries[j];
   if(!browserVoice(e)&&!(k==Kind::instrument&&browserPerformance(e)))continue;
   Bytes key;
   if(browserVoice(e))key=browserVoiceKey(e.raw);
   else{
    if(!seenPerformances.insert(e.raw).second)continue;
    try{key=browserAssetKey(temporary,resolver.importLibraryPatch(e.raw));}catch(const std::exception&){}
   }
   append({none,int(i),int(j),0,e.name,e.kind+" | "+banks[i].name+" | "+e.address,false},std::move(key));
  }
 }
 std::stable_sort(out.choices.begin(),out.choices.end(),[](const auto& a,const auto& b){return a.name<b.name;});
 std::map<std::string,size_t> names;
 for(const auto& c:out.choices)++names[c.name];
 for(auto& c:out.choices)if(c.asset&&names[c.name]>1){
  const auto* n=graph.find(c.asset);
  if(n&&n->origin.locator.find("Local waveform edit")!=std::string::npos){auto* raw=soundParameterSource(graph,c.asset);c.detail+=raw?" | Wave P"+waves::number(waves::reference(*raw).number):" | Edited waveform";}
  else if(n&&n->origin.locator.find("Local parameter edit")!=std::string::npos)c.detail+=" | Edited parameters";
  else c.detail+=" | "+std::string(c.current?"Assigned version":"Separate version");
 }
 if(out.choices.empty())out.notice="Import a patch bank to add available choices.";
 return out;
}
// Import one exact record and resolve its dependencies within that bank only.
inline Id importBrowserRecord(Graph& graph,const sy85::library::Bank& bank,int entry){
 if(entry<0||size_t(entry)>=bank.entries.size())return none;
 const auto& selected=bank.entries[size_t(entry)];
 if(!browserVoice(selected)&&!browserPerformance(selected))return none;
 try{
  dep::Index index;
  std::set<Bytes> seen;
  for(const auto& e:bank.entries)if(auto slot=dep::address(e.raw);slot&&seen.insert(e.raw).second){
   index.records[*slot].push_back(e.raw);++index.count;
  }
  Sy85Dependencies resolver(graph,index,"Library bank: "+sy85::library::checkedName(bank.name));
  return resolver.importLibraryPatch(selected.raw);
 }catch(const std::exception&){return none;}
}
}
