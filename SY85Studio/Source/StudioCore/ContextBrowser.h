#pragma once
#include "SoundParameters.h"
#include "PerformanceParameters.h"
#include "ProjectCodec.h"
#include "../BridgeState.h"
#include "GraphLibrary.h"
#include "WorkspaceNavigation.h"

namespace sy85::studio {
enum class BrowserKind { native, arrangements, instruments, voices, waves, samples };
struct BrowserChoice {
 Id asset=none;
 int bank=-1,entry=-1,wave=0;
 std::string name,detail;
 bool current=false;
 bool operator==(const BrowserChoice&)const=default;
};
struct BrowserContext {
 BrowserKind kind=BrowserKind::native;
 Id root=none,target=none;
 HierarchySelection selection;
 std::string title,notice;
 std::vector<BrowserChoice> choices;
 bool draft=false,busy=false;
 bool operator==(const BrowserContext&)const=default;
};
inline BrowserKind browserKind(const HierarchyView& view,bool draft){
 const auto f=view.selection().focus;
 if(f==Focus::root)return draft?(view.tracks()?BrowserKind::arrangements:BrowserKind::instruments):BrowserKind::native;
 if(f==Focus::track||(f==Focus::instrument&&view.tracks()))return BrowserKind::instruments;
 if(f==Focus::layer)return BrowserKind::voices;
 if(f==Focus::sound)return BrowserKind::waves;
 if(f==Focus::waveform||f==Focus::sample)return BrowserKind::samples;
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
inline BrowserContext contextBrowser(const HierarchyView& view,bool draft,bool busy,const std::vector<sy85::library::Bank>& banks){
 BrowserContext out;
 out.kind=browserKind(view,draft);out.root=view.project().active;out.selection=view.selection();out.draft=draft;out.busy=busy;
 auto b=view.branch();
 const auto& graph=view.project().graph;
 out.notice="Select to assign in project. Select current again to preview; no bank write.";
 switch(out.kind){
 case BrowserKind::native:return out;
 case BrowserKind::arrangements:out.title="Arrangements";out.target=b.root;break;
 case BrowserKind::instruments:out.title=b.track?"Instruments for track "+std::to_string(out.selection.track+1):"Instruments";out.target=b.instrument;break;
 case BrowserKind::voices:out.title="Voices for layer "+std::string(1,char('A'+std::max(0,out.selection.layer)));out.target=b.sound;break;
 case BrowserKind::waves:{
  out.title="Waveforms for "+view.name(b.sound,"Sound");out.target=b.waveform;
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
 const bool root=out.selection.focus==Focus::root||(!b.track&&out.kind==BrowserKind::instruments);
 const auto k=out.kind==BrowserKind::arrangements?Kind::arrangement:out.kind==BrowserKind::instruments?Kind::instrument:Kind::sound;
 const auto rootChoices=root?workspaceRoots(view.project()):std::vector<WorkspaceRoot>{};
 for(const auto& [id,n]:graph.nodes()){
  if(n.kind()!=k)continue;
  if(root){
   const auto& roots=rootChoices;
   if(std::none_of(roots.begin(),roots.end(),[&](const auto& r){return r.id==id;}))continue;
  }
  if(id!=out.target&&(k==Kind::sound?!soundParameterSource(graph,id):k==Kind::instrument&&!performanceMixSource(graph,id)&&
       !soundParameterSource(graph,graph.get<Instrument>(id)->layers[0].sound)))continue;
  out.choices.push_back({id,-1,-1,0,n.name,k==Kind::instrument?(performanceMixSource(graph,id)?"Performance | Project":"Voice instrument | Project"):"Project",id==out.target});
 }
 if(root){out.notice="Choose a saved project root.";return out;}
 if(k==Kind::instrument||k==Kind::sound)for(size_t i=0;i<banks.size();++i)for(size_t j=0;j<banks[i].entries.size();++j){
  const auto& e=banks[i].entries[j];
  if(!browserVoice(e)&&!(k==Kind::instrument&&browserPerformance(e)))continue;
  out.choices.push_back({none,int(i),int(j),0,e.name,e.kind+" | "+banks[i].name+" | "+e.address,false});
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
