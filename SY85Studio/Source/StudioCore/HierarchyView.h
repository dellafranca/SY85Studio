#pragma once
#include "DependencyTree.h"

namespace sy85::studio {
// Immutable snapshot navigation. Indices identify positions, not native
// memory slots or hardware authority. No edit or MIDI methods exist here.
enum class Focus {root,instrument,sound,waveform,sample,track,layer};
struct HierarchySelection {
 int track=-1,layer=-1,zone=-1;
 Focus focus=Focus::root;
 bool operator==(const HierarchySelection&)const=default;
};
struct HierarchyBranch {
 Id root=none,instrument=none,sound=none,waveform=none,sample=none;
 std::optional<Track> track;
 std::optional<Layer> layer;
 std::optional<Zone> zone;
};

class HierarchyView {
 Project project_;
 HierarchySelection selection_;
 const Arrangement* arrangement()const{return project_.graph.get<Arrangement>(project_.active);}
 static int defaultTrack(const Arrangement& a){
  for(int i=0;i<int(a.tracks.size());++i)if(a.tracks[i].enabled&&a.tracks[i].instrument)return i;
  for(int i=0;i<int(a.tracks.size());++i)if(a.tracks[i].instrument)return i;
  return 0;
 }
 static int defaultLayer(const Instrument& a){
  for(int i=0;i<int(a.layers.size());++i)if(a.layers[i].enabled&&a.layers[i].sound)return i;
  for(int i=0;i<int(a.layers.size());++i)if(a.layers[i].sound)return i;
  return 0;
 }
 Id instrumentId()const{
  if(const auto* a=arrangement())
   return selection_.track>=0&&selection_.track<int(a->tracks.size())?a->tracks[selection_.track].instrument:none;
  return project_.graph.get<Instrument>(project_.active)?project_.active:none;
 }
 Id soundId()const{
  auto* i=project_.graph.get<Instrument>(instrumentId());
  return i&&selection_.layer>=0&&selection_.layer<int(i->layers.size())?i->layers[selection_.layer].sound:none;
 }
 Id waveformId()const{
  const auto* s=project_.graph.get<Sound>(soundId());return s?s->waveform:none;
 }
 void normalise(){
  if(const auto* a=arrangement()){
   if(selection_.track<0||selection_.track>=int(a->tracks.size())){selection_.track=defaultTrack(*a);selection_.layer=-1;selection_.zone=-1;}
  }else selection_.track=-1;
  if(const auto* i=project_.graph.get<Instrument>(instrumentId())){
   if(selection_.layer<0||selection_.layer>=int(i->layers.size())){selection_.layer=defaultLayer(*i);selection_.zone=-1;}
  }else {selection_.layer=-1;selection_.zone=-1;}
  if(const auto* w=project_.graph.get<Waveform>(waveformId());w&&!w->zones.empty()){
   if(selection_.zone<0||selection_.zone>=int(w->zones.size()))selection_.zone=0;
  }else selection_.zone=-1;
 }
public:
 explicit HierarchyView(Project project,HierarchySelection selection={}):project_(std::move(project)),selection_(selection){
  // Constructed from a validated project snapshot; invalid root yields an
  // explicitly empty view instead of an invalid pointer.
  if(!project_.valid())project_.active=none;
  normalise();
 }
 const Project& project()const{return project_;}
 HierarchySelection selection()const{return selection_;}
 const Arrangement* tracks()const{return arrangement();}
 const Instrument* layers()const{return project_.graph.get<Instrument>(instrumentId());}
 const Waveform* zones()const{return project_.graph.get<Waveform>(waveformId());}
 const Node* node(Id id)const{return project_.graph.find(id);}
 bool selectTrack(int index){
  auto a=arrangement();if(!a||index<0||index>=int(a->tracks.size()))return false;
  if(selection_.track!=index){selection_.track=index;selection_.layer=-1;selection_.zone=-1;}
  selection_.focus=Focus::track;normalise();return true;
 }
 bool selectLayer(int index){
  auto i=layers();if(!i||index<0||index>=int(i->layers.size()))return false;
  if(selection_.layer!=index){selection_.layer=index;selection_.zone=-1;}
  selection_.focus=Focus::layer;normalise();return true;
 }
 bool selectZone(int index){
  auto w=zones();if(!w||index<0||index>=int(w->zones.size()))return false;
  selection_.zone=index;selection_.focus=Focus::sample;return true;
 }
 void focus(Focus value){selection_.focus=value;}
 HierarchyBranch branch()const{
  HierarchyBranch b;b.root=project_.active;b.instrument=instrumentId();b.sound=soundId();b.waveform=waveformId();
  if(auto* a=arrangement();a&&selection_.track>=0)b.track=a->tracks[selection_.track];
  if(auto* i=layers();i&&selection_.layer>=0)b.layer=i->layers[selection_.layer];
  if(auto* w=zones();w&&selection_.zone>=0){b.zone=w->zones[selection_.zone];b.sample=b.zone->sample;}
  return b;
 }
 Id focusedId()const{
  auto b=branch();
  switch(selection_.focus){
  case Focus::root:return b.root;
  case Focus::track:
  case Focus::instrument:return b.instrument;
  case Focus::layer:
  case Focus::sound:return b.sound;
  case Focus::waveform:return b.waveform;
  case Focus::sample:return b.sample;
  }
  return none;
 }
 std::string name(Id id,std::string fallback="Unassigned")const{
  if(auto* n=node(id))return n->name;
  return fallback;
 }
 std::string caption(Id id,std::string fallback="Unassigned")const{
  if(auto* n=node(id))return std::string(kindName(n->kind()))+" #"+std::to_string(id)+(n->origin.unresolved?" [incomplete]":"")+" | "+n->name;
  return fallback;
 }
 std::string trackText(int index)const{
  auto a=tracks();if(!a||index<0||index>=int(a->tracks.size()))return {};
  auto& t=a->tracks[index];
  return "Track "+std::to_string(index+1)+" | MIDI CH "+std::to_string(t.channel)+(t.enabled?" | ON":" | OFF")+
    " | level "+std::to_string(t.volume)+" | "+name(t.instrument);
 }
 std::string layerText(int index)const{
  auto i=layers();if(!i||index<0||index>=int(i->layers.size()))return {};
  auto& l=i->layers[index];
  return "Layer "+std::string(1,char('A'+index))+(l.enabled?" | ON":" | OFF")+
    " | key "+std::to_string(l.low)+"-"+std::to_string(l.high)+" | vel "+std::to_string(l.velocityLow)+"-"+std::to_string(l.velocityHigh)+" | "+name(l.sound);
 }
 std::string zoneText(int index)const{
  auto w=zones();if(!w||index<0||index>=int(w->zones.size()))return {};
  auto& z=w->zones[index];
  return "Zone "+std::to_string(index+1)+" | key "+std::to_string(z.low)+"-"+std::to_string(z.high)+
   " | root "+std::to_string(z.root)+" | "+name(z.sample);
 }
 std::string selectedDetailsText(bool includeCaption=true)const{
  std::ostringstream out;
  const auto id=focusedId();
  if(auto* n=node(id)){
   if(includeCaption)out<<caption(id)<<" | revision "<<n->revision<<"\n";
   else out<<"Asset #"<<id<<" | Revision "<<n->revision<<"\n";
   const auto users=project_.graph.usedBy(id);
   if(!includeCaption)out<<"Used by: "<<users.size()<<" reference"<<(users.size()==1?"":"s")<<"\n";
   if(!n->origin.profile.empty())out<<"Profile: "<<n->origin.profile<<"\n";
   if(!n->origin.locator.empty())out<<"Source: "<<n->origin.locator<<"\n";
   if(!n->origin.native.empty())out<<"Preserved native metadata: "<<n->origin.native.size()<<" bytes\n";
   if(n->origin.unresolved)out<<"Incomplete dependency data; not verified hardware contents.\n";
   if(auto* sample=std::get_if<Sample>(&n->asset)){
    out<<"Sample locator: "<<(sample->source.empty()?"unavailable":sample->source)<<"\n";
    if(sample->rate&&sample->frames)out<<"Sample metadata: "<<sample->rate<<" Hz, "<<sample->frames<<" frames\n";
    else out<<"Sample rate and frame count unavailable\n";
    if(sample->loop)out<<"Loop: "<<sample->loop->start<<" to "<<sample->loop->end<<" (exclusive)\n";
   }
   if(auto* wave=std::get_if<Waveform>(&n->asset);wave&&wave->zones.empty())
    out<<"Sample zones / PCM unavailable; no sample data inferred.\n";
   if(includeCaption)out<<"Used by: "<<users.size()<<" reference"<<(users.size()==1?"":"s")<<"\n";
   constexpr size_t limit=32;
   for(size_t j=0;j<std::min(users.size(),limit);++j){
    const auto& u=users[j];auto* owner=node(u.owner);
    if(!owner)continue;
    out<<" - "<<caption(u.owner);
    if(auto* a=std::get_if<Arrangement>(&owner->asset))
     out<<" | track "<<u.position+1<<(a->tracks[u.position].enabled?" ON":" OFF");
    else if(auto* i=std::get_if<Instrument>(&owner->asset))
     out<<" | layer "<<char('A'+u.position)<<(i->layers[u.position].enabled?" ON":" OFF");
    else if(owner->kind()==Kind::waveform)out<<" | zone "<<u.position+1;
    out<<"\n";
   }
   if(users.size()>limit)out<<" ... "<<users.size()-limit<<" further references\n";
  }else out<<"No asset at this position. Missing and unassigned references are not substituted.\n";
  return out.str();
 }
 std::string inspectorText()const{
  const auto b=branch();
  std::ostringstream out;
  out<<"SY85 Studio | Read-only hierarchy snapshot\n"
     <<caption(b.root,"No arrangement or instrument selected")<<"\n";
  if(b.track)out<<trackText(selection_.track)<<"\n";
  if(b.instrument&&b.instrument!=b.root)out<<caption(b.instrument)<<"\n";
  if(b.layer)out<<layerText(selection_.layer)<<"\n";
  if(b.sound)out<<caption(b.sound)<<"\n";
  if(b.waveform)out<<caption(b.waveform)<<"\n";
  if(b.zone)out<<zoneText(selection_.zone)<<"\n";
  if(b.sample)out<<caption(b.sample)<<"\n";
  out<<"\nSelected asset\n";
  out<<selectedDetailsText();
  out<<"\nLocal graph only. No MIDI, patch write or audio metering.\n";
  return out.str();
 }
};
}
