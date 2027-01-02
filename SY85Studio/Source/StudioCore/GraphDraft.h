#pragma once
#include "ProjectCodec.h"
#include "GraphLibrary.h"
#include "WorkspaceNavigation.h"
#include "SoundParameters.h"
#include "PerformanceParameters.h"
#include "TrackParameters.h"
#include "ContextBrowser.h"
#include <deque>
#include <string_view>

namespace sy85::studio {
// Local graph transactions only. History is bounded and restores project-local
// IDs without ever reusing a detached ID, even after undo and a new branch.
class GraphDraft {
 struct History { Bytes bytes; std::string label; };
 static constexpr size_t maxHistory=24,maxHistoryBytes=64*1024*1024;
 Project current_;
 Id highWater_;
 uint64_t generation_=1;
 std::deque<History> undo_,redo_;
 std::string message_="Local draft ready. Select a track or layer.";
 static size_t byteCount(const std::deque<History>& history){
  size_t n=0;for(const auto& h:history)n+=h.bytes.size();return n;
 }
 static void push(std::deque<History>& history,History entry){
  history.push_back(std::move(entry));
  while(history.size()>maxHistory||byteCount(history)>maxHistoryBytes)history.pop_front();
 }
 bool fail(std::string s){message_=std::move(s);return false;}
 bool guard(uint64_t expected){return expected==generation_||fail("Selection changed. Select the target again.");}
 static std::string independentName(const Node& node){
  constexpr std::string_view suffix=" (independent)";
  return node.name.substr(0,maxText-suffix.size())+std::string(suffix);
 }
 template<typename F> bool change(uint64_t expected,std::string label,F edit){
  if(!guard(expected))return false;
  auto next=current_;
  if(!edit(next.graph))return false;
  if(next==current_)return fail("No change.");
  auto before=project::encode(current_),after=project::encode(next);
  if(!before||!after)return fail("Draft exceeds graph limits. No change made.");
  push(undo_,{std::move(*before),label});redo_.clear();
  current_=std::move(next);highWater_=std::max(highWater_,current_.graph.nextId());
  ++generation_;message_=std::move(label)+". Local draft only.";return true;
 }
 template<class T> static bool replace(Graph& graph,Id id,const T& value){
  auto n=graph.find(id);return n&&graph.replace(id,n->revision,n->name,value,n->origin);
 }
 bool editable(const Graph& graph,Id id){
  // Disabled uses count too; changes must not silently alter another track.
  if(graph.usedBy(id).size()>1)return fail("Instrument is shared. Select its track and make it independent first.");
  return true;
 }
 bool reachableInstrument(Id id)const{
  return current_.graph.get<Instrument>(id)&&current_.graph.closure(current_.active).count(id)!=0;
 }
 bool replay(uint64_t expected,std::deque<History>& from,std::deque<History>& to,const char* verb){
  if(!guard(expected))return false;
  if(from.empty())return fail("No history available.");
  auto restored=project::decode(from.back().bytes);
  auto prior=project::encode(current_);
  if(!restored||!prior)return fail("History unavailable. No change made.");
  auto graph=Graph::restore(restored->graph.nodes(),highWater_);
  if(!graph)return fail("History graph invalid. No change made.");
  restored->graph=std::move(*graph);
  // Undo/redo edits the graph, not the user's navigation. Keep the
  // current root if it still exists; otherwise use the restored root.
  selectWorkspaceRoot(*restored,current_.active);
  auto label=from.back().label;
  push(to,{std::move(*prior),label});from.pop_back();
  current_=std::move(*restored);++generation_;
  message_=std::string(verb)+" "+label+". Local draft only.";return true;
 }
public:
 explicit GraphDraft(Project p):current_(std::move(p)),highWater_(current_.graph.nextId()){}
 const Project& project()const{return current_;}
 uint64_t generation()const{return generation_;}
 const std::string& message()const{return message_;}
 bool chooseRoot(Id id,uint64_t expected){
  if(!guard(expected))return false;
  if(!selectWorkspaceRoot(current_,id))return fail("Choose an available graph root.");
  ++generation_;message_="Graph root selected. Local draft only.";return true;
 }
 // A previously read Song is a new local arrangement, not a MIDI selection.
 bool chooseCatalogSong(const Bytes& raw,uint64_t expected){
  if(!guard(expected)||!multi::valid(raw)||raw[2]!=0)return fail("Song snapshot unavailable.");
  for(const auto& [id,n]:current_.graph.nodes())if(browserSongSlot(n)==raw[31])return chooseRoot(id,expected);
  Id id=none;
  std::optional<sy85::ProjectState> old;
  if(current_.originalV1)old=sy85::decodeProjectState(*current_.originalV1);
  auto index=dep::index(old?std::span<const uint8_t>(old->multiBackup):std::span<const uint8_t>{});
  if(!index)return fail("Patch backup unavailable.");
  if(!change(expected,"Opened "+browserSongName(raw),[&](Graph& g){
   try{Sy85Dependencies resolver(g,*index,"Song catalogue local copy");id=resolver.importMulti(raw);return id!=none;}
   catch(const std::exception&){return fail("Could not open Song snapshot.");}
  }))return false;
  return chooseRoot(id,generation_);
 }
 bool canUndo()const{return !undo_.empty();}
 bool canRedo()const{return !redo_.empty();}
 bool undo(uint64_t expected){return replay(expected,undo_,redo_,"Undid");}
 bool redo(uint64_t expected){return replay(expected,redo_,undo_,"Redid");}
 // One browser click is one project transaction, including any required
 // copy-on-write along the selected branch. Native bank bytes are never written.
 bool chooseBrowser(HierarchySelection selection,const BrowserChoice& choice,const sy85::library::Bank* bank,uint64_t expected){
  if(!guard(expected))return false;
  HierarchyView v(current_,selection);const auto b=v.branch();const auto kind=browserKind(v,true);
  if(choice.current)return fail("Already selected.");
  if(kind==BrowserKind::arrangements||(kind==BrowserKind::instruments&&!b.track))
   return choice.asset&&chooseRoot(choice.asset,expected);
  return change(expected,"Selected "+choice.name,[&](Graph& g){
   Id target=choice.asset;
   if(bank){
    auto imported=importBrowserRecord(g,*bank,choice.entry);
    if(!imported)return fail("Patch unavailable or graph limit reached.");
    target=kind==BrowserKind::voices?g.get<Instrument>(imported)->layers[0].sound:imported;
   }
   if(kind==BrowserKind::instruments){
    const auto* a=g.get<Arrangement>(b.root);
    if(!a||!b.track||!g.get<Instrument>(target)||target==b.instrument)return fail("Choose a different Instrument.");
    if(!g.usedBy(target).empty()){auto copy=g.clone(target,g.find(target)->name);if(!copy)return fail("Could not copy Instrument.");target=*copy;}
    auto revised=*a;revised.tracks[size_t(selection.track)].instrument=target;
    return replace(g,b.root,revised);
   }
   if((kind!=BrowserKind::voices&&kind!=BrowserKind::waves)||!b.layer)return fail("Choose a layer or Sound.");
   if(kind==BrowserKind::voices&&(!soundParameterSource(g,target)||target==b.sound))return fail("Choose a different backed-up Voice.");
   if(kind==BrowserKind::waves&&(!soundParameterSource(g,b.sound)||choice.wave<1||choice.wave>244))return fail("No supported preset Voice.");
   Id instrument=b.instrument;
   if(g.usedBy(instrument).size()>1){
    if(!b.track)return fail("Shared Instrument: select its track first.");
    auto copy=g.clone(instrument,independentName(*g.find(instrument)));
    if(!copy)return fail("Could not copy Instrument.");
    auto revised=*g.get<Arrangement>(b.root);revised.tracks[size_t(selection.track)].instrument=*copy;
    if(!replace(g,b.root,revised))return fail("Could not isolate track.");
    instrument=*copy;
   }
   auto revised=*g.get<Instrument>(instrument);
   auto& layer=revised.layers[size_t(selection.layer)];
   if(kind==BrowserKind::waves){
    auto* raw=soundParameterSource(g,b.sound);Bytes next;
    try{next=waves::stage(*raw,choice.wave);}catch(const std::exception&){return fail("Unsupported waveform reference.");}
    if(next==*raw)return fail("Already selected.");
    Bytes key{next[waves::bankOffset],next[waves::msOffset],next[waves::lsOffset]};
    Id wave=none;
    for(const auto& [id,n]:g.nodes())if(n.kind()==Kind::waveform&&n.origin.profile=="SY85"&&n.origin.native==key&&std::get<Waveform>(n.asset).zones.empty()){wave=id;break;}
    if(!wave){auto added=g.add("P"+waves::number(choice.wave)+" "+std::string(waves::names[choice.wave]),Waveform{},Origin{"SY85","Preset waveform | PCM unavailable",key,true});if(!added)return fail("Could not add waveform.");wave=*added;}
    auto* sound=g.find(b.sound);auto origin=sound->origin;origin.native=std::move(next);
    constexpr std::string_view suffix=" | Local waveform edit";
    origin.locator.resize(std::min(origin.locator.size(),maxText-suffix.size()));origin.locator+=suffix;
    auto newSound=g.add(sound->name,Sound{wave},std::move(origin));
    if(!newSound)return fail("Could not copy Sound.");
    target=*newSound;
   }
   if(kind==BrowserKind::voices){
    if(!g.usedBy(target).empty()){auto copy=g.clone(target,g.find(target)->name);if(!copy)return fail("Could not isolate Voice.");target=*copy;}
   }
   layer.sound=target;
   const auto* n=g.find(instrument);
   const bool singleVoice=!performanceMixSource(g,instrument)&&selection.layer==0&&
     std::none_of(revised.layers.begin()+1,revised.layers.end(),[](const Layer& l){return l.sound!=none;});
   if(singleVoice&&kind==BrowserKind::voices)
    return g.replace(instrument,n->revision,g.find(target)->name,revised,n->origin)||fail("Invalid assignment.");
   return replace(g,instrument,revised)||fail("Invalid assignment.");
  });
 }
 bool importBank(const sy85::library::Bank& bank,uint64_t expected){
  LibraryImport stats;
  if(!change(expected,"Imported library bank: "+bank.name,[&](Graph& graph){
   auto imported=importLibraryBank(graph,bank);
   if(!imported)return fail("Bank invalid or graph capacity exceeded; no change made.");
   stats=std::move(*imported);
   if(!stats.patches)return fail("Bank contains no supported Voice, Drum or Performance records.");
   return true;
  }))return false;
  message_="Imported "+std::to_string(stats.patches)+" patches; "+std::to_string(stats.duplicates)+" duplicates, "+
   std::to_string(stats.skipped)+" unsupported skipped; "+std::to_string(stats.ambiguousSlots)+
   " ambiguous addresses. Local draft only.";
  return true;
 }
private:
 template<class F> bool track(size_t index,uint64_t expected,std::string label,F edit){
  return change(expected,std::move(label)+" (track "+std::to_string(index+1)+")",[&](Graph& g){
   auto a=g.get<Arrangement>(current_.active);
   if(!a||index>=a->tracks.size())return fail("Select an arrangement track.");
   auto revised=*a;auto& t=revised.tracks[index];
   if(!edit(g,t))return false;
   if(revised==*a)return fail("No change.");
   return replace(g,current_.active,revised)||fail("Invalid track edit.");
  });
 }
public:
 bool assignTrack(size_t index,Id target,uint64_t expected){
  return track(index,expected,"Assigned Instrument",[&](Graph& g,Track& t){
   if(target&&!g.get<Instrument>(target))return fail("Choose an existing Instrument.");
   if(!target&&t.enabled)return fail("Disable track before clearing its Instrument.");
   t.instrument=target;return true;
  });
 }
 bool editTrackParameter(Id id,uint64_t revision,TrackParameter key,int value,uint64_t expected){
  const auto spec=trackMixSpec(key);
  return change(expected,"Edited "+std::string(spec?spec->name:"Track parameter"),[&](Graph& g){
   const auto* node=g.find(id);const auto* a=g.get<Arrangement>(id);
   if(id!=current_.active||!node||!a||node->revision!=revision)return fail("Arrangement selection changed.");
   const auto* raw=trackMixSource(g,id);
   if(!raw)return fail("No matching native Multi mixer.");
   auto next=trackMixEdit(*raw,key,value);
   if(!next||*next==*raw)return fail("Unsupported or unchanged track parameter.");
   auto revised=*a;auto& t=revised.tracks[size_t(key.track)];
   if(key.field==mu::Field::enabled){if(value&&!t.instrument)return fail("Assign an Instrument before enabling.");t.enabled=value!=0;}
   if(key.field==mu::Field::volume)t.volume=uint8_t(value);
   auto origin=node->origin;origin.native=std::move(*next);
   constexpr std::string_view suffix=" | Local track mix edit";
   if(!origin.locator.ends_with(suffix)){origin.locator.resize(std::min(origin.locator.size(),maxText-suffix.size()));origin.locator+=suffix;}
   return g.replace(id,revision,node->name,revised,std::move(origin))||fail("Could not update Track.");
  });
 }
 bool enableTrack(size_t index,bool enabled,uint64_t expected){
  if(index<16&&trackMixSource(current_.graph,current_.active)){
   const auto* n=current_.graph.find(current_.active);
   return editTrackParameter(n->id,n->revision,{int(index),mu::Field::enabled},enabled?1:0,expected);
  }
  return track(index,expected,enabled?"Enabled track":"Disabled track",[&](Graph&,Track& t){
   if(enabled&&!t.instrument)return fail("Assign an Instrument before enabling.");
   t.enabled=enabled;return true;
  });
 }
 bool detachInstrument(size_t index,uint64_t expected){
  return track(index,expected,"Made Instrument independent",[&](Graph& g,Track& t){
   auto n=g.find(t.instrument);if(!n)return fail("Track has no Instrument.");
   auto id=g.clone(t.instrument,independentName(*n));
   if(!id)return fail("Could not copy Instrument.");
   t.instrument=*id;return true;
  });
 }
private:
 template<class F> bool layer(Id id,size_t index,uint64_t expected,std::string label,F edit){
  return change(expected,std::move(label)+" (Instrument #"+std::to_string(id)+", layer "+std::string(1,char('A'+std::min(index,size_t(4))))+")",[&](Graph& g){
   if(!reachableInstrument(id))return fail("Select an Instrument in this hierarchy.");
   auto i=g.get<Instrument>(id);
   if(!i||index>=i->layers.size())return fail("Select a layer.");
   if(!editable(g,id))return false;
   auto revised=*i;
   if(!edit(g,revised.layers[index]))return false;
   if(revised==*i)return fail("No change.");
   return replace(g,id,revised)||fail("Invalid layer edit.");
  });
 }
public:
 // A parameter edit is a regular draft transaction, with exact revision
 // and generation guards and no native bank/mode authority.
 bool editSoundParameter(Id id,uint64_t revision,int index,int value,uint64_t expected){
  return change(expected,"Edited "+std::string(soundParameterAllowed(index)?sy85::parameters[index].name:"Sound parameter"),[&](Graph& g){
   const auto* node=g.find(id);
   if(!node||node->revision!=revision||!g.closure(current_.active).contains(id))return fail("Sound selection changed.");
   if(soundShared(g,id))return fail("Sound or parent Instrument is shared. Make the reference independent first.");
   auto* raw=soundParameterSource(g,id);
   if(!raw)return fail("No matching normal Voice backup for this Sound.");
   auto next=soundParameterEdit(*raw,index,value);
   if(!next)return fail("Parameter unsupported or out of range.");
   if(*next==*raw)return fail("No change.");
   auto origin=node->origin;
   origin.native=std::move(*next);
   // The originalV1 bytes and archived bank remain untouched. A modified
   // node is no longer an unchanged candidate for arrangement allocation.
   constexpr std::string_view suffix=" | Local parameter edit";
   if(!origin.locator.ends_with(suffix)){
    origin.locator.resize(std::min(origin.locator.size(),maxText-suffix.size()));
    origin.locator+=suffix;
   }
   return g.replace(id,revision,node->name,node->asset,std::move(origin))||fail("Could not update Sound.");
  });
 }
 bool editPerformanceParameter(Id id,uint64_t revision,PerformanceParameter key,int value,uint64_t expected){
  const auto spec=performanceMixSpec(key);
  return change(expected,"Edited "+std::string(spec?spec->name:"Instrument parameter"),[&](Graph& g){
   auto* node=g.find(id);auto* inst=g.get<Instrument>(id);
   if(!node||!inst||node->revision!=revision||!reachableInstrument(id))return fail("Instrument selection changed.");
   if(!editable(g,id))return false;
   const auto* raw=performanceMixSource(g,id);
   if(!raw)return fail("No supported Performance data.");
   auto next=performanceMixEdit(*raw,key,value);
   if(!next)return fail("Unsupported mix parameter or value.");
   auto revised=*inst;
   if(performanceSwitch(key)){
    auto& layer=revised.layers[size_t(key.layer)];
    if(value&&!layer.sound)return fail("Assign a Sound before enabling.");
    layer.enabled=value!=0;
   }else if(performanceRange(key)){
    auto& layer=revised.layers[size_t(key.layer)];using F=sy85::pf::Field;
    switch(F(key.index)){
     case F::noteLow:layer.low=uint8_t(value);break;
     case F::noteHigh:layer.high=uint8_t(value);break;
     case F::velLow:layer.velocityLow=uint8_t(value);break;
     case F::velHigh:layer.velocityHigh=uint8_t(value);break;
     default:break;
    }
   }
   if(*next==*raw&&revised==*inst)return fail("No change.");
   auto origin=node->origin;origin.native=std::move(*next);
   constexpr std::string_view suffix=" | Local parameter edit";
   if(!origin.locator.ends_with(suffix)){origin.locator.resize(std::min(origin.locator.size(),maxText-suffix.size()));origin.locator+=suffix;}
   return g.replace(id,revision,node->name,revised,std::move(origin))||fail("Could not update Instrument.");
  });
 }
 bool editPerformanceKeyRange(Id id,uint64_t revision,int layerIndex,int low,int high,uint64_t expected){
  return change(expected,"Edited keyboard split",[&](Graph& g){
   const auto* node=g.find(id);const auto* inst=g.get<Instrument>(id);
   if(!node||!inst||node->revision!=revision||!reachableInstrument(id)||layerIndex<0||size_t(layerIndex)>=inst->layers.size())return fail("Instrument selection changed.");
   if(!editable(g,id))return false;
   auto* raw=performanceMixSource(g,id);if(!raw)return fail("No supported Performance data.");
   auto next=performanceKeyRangeEdit(*raw,layerIndex,low,high);
   if(!next||*next==*raw)return fail("Invalid or unchanged split.");
   auto revised=*inst;auto& l=revised.layers[size_t(layerIndex)];l.low=uint8_t(low);l.high=uint8_t(high);
   auto origin=node->origin;origin.native=std::move(*next);
   constexpr std::string_view suffix=" | Local parameter edit";
   if(!origin.locator.ends_with(suffix)){origin.locator.resize(std::min(origin.locator.size(),maxText-suffix.size()));origin.locator+=suffix;}
   return g.replace(id,revision,node->name,revised,std::move(origin))||fail("Could not update keyboard split.");
  });
 }
 bool assignLayer(Id id,size_t index,Id target,uint64_t expected){
  return layer(id,index,expected,"Assigned Sound",[&](Graph& g,Layer& l){
   if(target&&!g.get<Sound>(target))return fail("Choose an existing Sound.");
   if(!target&&l.enabled)return fail("Disable layer before clearing its Sound.");
   l.sound=target;return true;
  });
 }
 bool enableLayer(Id id,size_t index,bool enabled,uint64_t expected){
  if(index<4&&performanceMixSource(current_.graph,id)){
   const auto* node=current_.graph.find(id);
   return editPerformanceParameter(id,node->revision,{int(index),int(sy85::pf::Field::enabled)},enabled?1:0,expected);
  }
  return layer(id,index,expected,enabled?"Enabled layer":"Disabled layer",[&](Graph&,Layer& l){
   if(enabled&&!l.sound)return fail("Assign a Sound before enabling.");
   l.enabled=enabled;return true;
  });
 }
 bool detachSound(Id id,size_t index,uint64_t expected){
  return layer(id,index,expected,"Made Sound independent",[&](Graph& g,Layer& l){
   auto n=g.find(l.sound);if(!n)return fail("Layer has no Sound.");
   auto copy=g.clone(l.sound,independentName(*n));
   if(!copy)return fail("Could not copy Sound.");
   l.sound=*copy;return true;
  });
 }
};
}
