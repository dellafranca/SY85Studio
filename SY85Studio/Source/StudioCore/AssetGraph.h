#pragma once
#include <algorithm>
#include <array>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

// Headless, project-local value model. No JUCE, MIDI, files or device authority.
namespace sy85::studio {
using Bytes=std::vector<uint8_t>;
using Id=uint64_t;
inline constexpr Id none=0;
inline constexpr size_t maxNodes=4096,maxZones=128,maxText=1024,maxNative=4096;
struct Origin {
 std::string profile,locator; // source metadata, never proof of live slot contents
 Bytes native;
 bool unresolved=false;
 bool operator==(const Origin&)const=default;
};
struct Loop {
 uint64_t start=0,end=0; // end exclusive, in sample frames
 bool operator==(const Loop&)const=default;
};
struct Sample {
 std::string source; // local asset locator only; not fetched/opened by model
 uint32_t rate=0;
 uint64_t frames=0;
 std::optional<Loop> loop;
 bool operator==(const Sample&)const=default;
};
struct Zone {
 Id sample=none;
 uint8_t low=0,high=127,root=60;
 bool operator==(const Zone&)const=default;
};
struct Waveform {
 std::vector<Zone> zones;
 bool operator==(const Waveform&)const=default;
};
struct Sound {
 Id waveform=none;
 bool operator==(const Sound&)const=default;
};
struct Layer {
 Id sound=none;
 bool enabled=false;
 uint8_t low=0,high=127,velocityLow=1,velocityHigh=127;
 bool operator==(const Layer&)const=default;
};
struct Instrument {
 std::array<Layer,4> layers{};
 bool operator==(const Instrument&)const=default;
};
struct Track {
 Id instrument=none;
 bool enabled=false;
 uint8_t channel=1,volume=127;
 bool operator==(const Track&)const=default;
};
struct Arrangement {
 std::array<Track,16> tracks{};
 Arrangement(){for(size_t i=0;i<tracks.size();++i)tracks[i].channel=uint8_t(i+1);}
 bool operator==(const Arrangement&)const=default;
};
// Variant indices are persisted; append, never reorder.
using Asset=std::variant<Sample,Waveform,Sound,Instrument,Arrangement>;
enum class Kind:uint8_t {sample,waveform,sound,instrument,arrangement};
struct Node {
 Id id=none;
 uint64_t revision=1;
 std::string name;
 Origin origin;
 Asset asset;
 Kind kind()const{return Kind(asset.index());}
 bool operator==(const Node&)const=default;
};
struct Use {
 Id owner=none;
 size_t position=0; // track/layer/zone index; zero for Sound's waveform
 auto operator<=>(const Use&)const=default;
};
struct Edge {Id target; Kind kind; size_t position;};
inline std::vector<Edge> edges(const Asset& a){
 std::vector<Edge> out;
 auto add=[&](Id id,Kind kind,size_t pos){if(id)out.push_back({id,kind,pos});};
 std::visit([&](const auto& x){
  using T=std::decay_t<decltype(x)>;
  if constexpr(std::is_same_v<T,Waveform>){for(size_t i=0;i<x.zones.size();++i)add(x.zones[i].sample,Kind::sample,i);}
  else if constexpr(std::is_same_v<T,Sound>)add(x.waveform,Kind::waveform,0);
  else if constexpr(std::is_same_v<T,Instrument>){for(size_t i=0;i<x.layers.size();++i)add(x.layers[i].sound,Kind::sound,i);}
  else if constexpr(std::is_same_v<T,Arrangement>){for(size_t i=0;i<x.tracks.size();++i)add(x.tracks[i].instrument,Kind::instrument,i);}
 },a);
 return out;
}
inline bool shape(const Node& n){
 if(!n.id||!n.revision||n.name.empty()||n.name.size()>maxText||
    n.origin.profile.size()>maxText||n.origin.locator.size()>maxText||n.origin.native.size()>maxNative)return false;
 return std::visit([](const auto& x){
  using T=std::decay_t<decltype(x)>;
  if constexpr(std::is_same_v<T,Sample>)return x.source.size()<=maxText && ((x.rate==0)==(x.frames==0)) &&
   (!x.loop || (x.loop->start<x.loop->end && x.loop->end<=x.frames));
  else if constexpr(std::is_same_v<T,Waveform>){
   if(x.zones.size()>maxZones)return false;
   for(auto& z:x.zones)if(z.low>z.high||z.high>127||z.root>127||!z.sample)return false;
  }else if constexpr(std::is_same_v<T,Instrument>){
   for(auto& l:x.layers)if(l.low>l.high||l.high>127||l.velocityLow<1||l.velocityLow>l.velocityHigh||l.velocityHigh>127||(l.enabled&&!l.sound))return false;
  }else if constexpr(std::is_same_v<T,Arrangement>){
   for(auto& t:x.tracks)if(t.channel<1||t.channel>16||t.volume>127||(t.enabled&&!t.instrument))return false;
  }
  return true;
 },n.asset);
}
class Graph {
 std::map<Id,Node> nodes_;
 Id next_=1;
 bool validNode(const Node& n)const{
  if(!shape(n))return false;
  for(auto e:edges(n.asset)){auto p=find(e.target);if(!p||p->kind()!=e.kind)return false;}
  return true;
 }
public:
 const auto& nodes()const{return nodes_;}
 Id nextId()const{return next_;}
 const Node* find(Id id)const{auto i=nodes_.find(id);return i==nodes_.end()?nullptr:&i->second;}
 template<typename T> const T* get(Id id)const{auto p=find(id);return p?std::get_if<T>(&p->asset):nullptr;}
 std::optional<Id> add(std::string name,Asset asset,Origin origin={}){
  if(nodes_.size()>=maxNodes||next_==std::numeric_limits<Id>::max())return {};
  Node n{next_,1,std::move(name),std::move(origin),std::move(asset)};
  if(!validNode(n))return {};
  nodes_.emplace(next_,std::move(n));return next_++;
 }
 // Optimistic revision guard; replacement cannot change node kind.
 bool replace(Id id,uint64_t expected,std::string name,Asset asset,Origin origin){
  auto i=nodes_.find(id);
  if(i==nodes_.end()||i->second.revision!=expected||expected==std::numeric_limits<uint64_t>::max()||i->second.asset.index()!=asset.index())return false;
  Node n{id,expected+1,std::move(name),std::move(origin),std::move(asset)};
  if(!validNode(n))return false;
  i->second=std::move(n);return true;
 }
 std::vector<Use> usedBy(Id id)const{
  std::vector<Use> out;
  if(id)for(auto& [owner,n]:nodes_)for(auto e:edges(n.asset))if(e.target==id)out.push_back({owner,e.position});
  return out;
 }
 std::set<Id> closure(Id root)const{
  std::set<Id> out;
  auto visit=[&](auto&& self,Id id)->void{auto n=find(id);if(n&&out.insert(id).second)for(auto e:edges(n->asset))self(self,e.target);};
  visit(visit,root);return out;
 }
 bool erase(Id id,uint64_t expected){
  auto p=find(id);if(!p||p->revision!=expected||!usedBy(id).empty())return false;
  return nodes_.erase(id)==1;
 }
 // Intentional shallow fork: independent patch edits, same waveform/sample references.
 std::optional<Id> clone(Id id,std::string name){
  auto p=find(id);if(!p)return {};return add(std::move(name),p->asset,p->origin);
 }
 // Atomic independent sound for one layer. Other references stay on the original.
 std::optional<Id> detachSound(Id instrument,size_t layer,uint64_t expected,std::string name){
  auto p=find(instrument);auto i=get<Instrument>(instrument);
  if(!p||!i||layer>=i->layers.size()||p->revision!=expected||!i->layers[layer].sound)return {};
  Graph staged=*this;auto copy=staged.clone(i->layers[layer].sound,std::move(name));
  if(!copy)return {};
  auto revised=*i;revised.layers[layer].sound=*copy;
  if(!staged.replace(instrument,expected,p->name,revised,p->origin))return {};
  *this=std::move(staged);return copy;
 }
 // Restore all nodes atomically; IDs are project-local and never recycled.
 static std::optional<Graph> restore(std::map<Id,Node> nodes,Id next){
  if(!next||nodes.size()>maxNodes)return {};
  Graph g;g.nodes_=std::move(nodes);g.next_=next;
  for(auto& [id,n]:g.nodes_)if(id!=n.id||id>=next||!g.validNode(n))return {};
  return g;
 }
 bool operator==(const Graph&)const=default;
};
struct Project {
 Graph graph;
 Id active=none; // selected Arrangement or Instrument; zero = no selection
 std::optional<Bytes> originalV1; // preserved original host bytes; empty is valid v1
 bool operator==(const Project&)const=default;
 bool valid()const{
  auto p=graph.find(active);
  return (!active||(p&&(p->kind()==Kind::arrangement||p->kind()==Kind::instrument)))&&
   (!originalV1||originalV1->size()<=1024*1024);
 }
};
}
