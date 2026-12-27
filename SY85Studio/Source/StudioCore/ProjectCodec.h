#pragma once
#include "AssetGraph.h"
#include <span>

namespace sy85::studio::project {
inline constexpr std::array<uint8_t,8> header{'S','Y','8','5','G','R',1,0};
inline constexpr size_t maxFile=32*1024*1024, maxLegacy=1024*1024;

// Separate, offline graph format. Never interpreted as a MIDI or legacy host packet.
// Integers are little-endian, strings/blobs length-prefixed; unknown versions fail closed.
namespace detail {
struct Writer {
 Bytes data;
 void u8(uint8_t x){data.push_back(x);}
 void integer(uint64_t x,size_t n){for(size_t i=0;i<n;++i)u8(uint8_t(x>>(8*i)));}
 void blob(std::span<const uint8_t> b){integer(b.size(),4);data.insert(data.end(),b.begin(),b.end());}
 void string(const std::string& s){blob({reinterpret_cast<const uint8_t*>(s.data()),s.size()});}
};
struct Reader {
 std::span<const uint8_t> data;
 size_t pos=0;
 bool ok=true;
 uint64_t integer(size_t n){
  if(!ok||n>data.size()-pos){ok=false;return 0;}
  uint64_t x=0;for(size_t i=0;i<n;++i)x|=uint64_t(data[pos++])<<(8*i);return x;
 }
 uint8_t u8(){return uint8_t(integer(1));}
 bool boolean(){auto x=u8();if(x>1)ok=false;return x==1;}
 Bytes blob(size_t limit){
  auto n=integer(4);
  if(!ok||n>limit||n>data.size()-pos){ok=false;return {};}
  Bytes b(data.begin()+pos,data.begin()+pos+size_t(n));pos+=size_t(n);return b;
 }
 std::string string(){auto b=blob(maxText);return {b.begin(),b.end()};}
};
inline void writeAsset(Writer& w,const Asset& a){
 std::visit([&](const auto& x){
  using T=std::decay_t<decltype(x)>;
  if constexpr(std::is_same_v<T,Sample>){
   w.string(x.source);w.integer(x.rate,4);w.integer(x.frames,8);w.u8(x.loop.has_value());
   if(x.loop){w.integer(x.loop->start,8);w.integer(x.loop->end,8);}
  }else if constexpr(std::is_same_v<T,Waveform>){
   w.integer(x.zones.size(),4);for(auto z:x.zones){w.integer(z.sample,8);w.u8(z.low);w.u8(z.high);w.u8(z.root);}
  }else if constexpr(std::is_same_v<T,Sound>)w.integer(x.waveform,8);
  else if constexpr(std::is_same_v<T,Instrument>){
   for(auto l:x.layers){w.integer(l.sound,8);w.u8(l.enabled);w.u8(l.low);w.u8(l.high);w.u8(l.velocityLow);w.u8(l.velocityHigh);}
  }else if constexpr(std::is_same_v<T,Arrangement>){
   for(auto t:x.tracks){w.integer(t.instrument,8);w.u8(t.enabled);w.u8(t.channel);w.u8(t.volume);}
  }
 },a);
}
inline Asset readAsset(Reader& r,Kind kind){
 switch(kind){
 case Kind::sample:{
  Sample s;s.source=r.string();s.rate=uint32_t(r.integer(4));s.frames=r.integer(8);
  if(r.boolean()){Loop l;l.start=r.integer(8);l.end=r.integer(8);s.loop=l;}return s;
 }
 case Kind::waveform:{
  Waveform w;auto n=r.integer(4);if(n>maxZones){r.ok=false;return w;}
  for(size_t i=0;i<n&&r.ok;++i){Zone z;z.sample=r.integer(8);z.low=r.u8();z.high=r.u8();z.root=r.u8();w.zones.push_back(z);}return w;
 }
 case Kind::sound:return Sound{r.integer(8)};
 case Kind::instrument:{
  Instrument x;for(auto& l:x.layers){l.sound=r.integer(8);l.enabled=r.boolean();l.low=r.u8();l.high=r.u8();l.velocityLow=r.u8();l.velocityHigh=r.u8();}return x;
 }
 case Kind::arrangement:{
  Arrangement x;for(auto& t:x.tracks){t.instrument=r.integer(8);t.enabled=r.boolean();t.channel=r.u8();t.volume=r.u8();}return x;
 }
 }
 r.ok=false;return Sample{};
}
}
inline std::optional<Bytes> encode(const Project& p){
 if(!p.valid())return {};
 detail::Writer w;
 w.data.assign(header.begin(),header.end());
 w.integer(p.active,8);w.integer(p.graph.nextId(),8);
 w.u8(p.originalV1.has_value());if(p.originalV1)w.blob(*p.originalV1);
 w.integer(p.graph.nodes().size(),4);
 for(const auto& [id,n]:p.graph.nodes()){
  w.integer(id,8);w.integer(n.revision,8);w.u8(uint8_t(n.kind()));
  w.string(n.name);w.string(n.origin.profile);w.string(n.origin.locator);
  w.blob(n.origin.native);w.u8(n.origin.unresolved);
  detail::writeAsset(w,n.asset);
  if(w.data.size()>maxFile)return {};
 }
 return w.data;
}
inline std::optional<Project> decode(std::span<const uint8_t> b){
 if(b.size()<header.size()||b.size()>maxFile||!std::equal(header.begin(),header.end(),b.begin()))return {};
 detail::Reader r{b.subspan(header.size())};
 Project p;p.active=r.integer(8);auto next=r.integer(8);
 if(r.boolean())p.originalV1=r.blob(maxLegacy);
 auto count=r.integer(4);if(!r.ok||count>maxNodes)return {};
 std::map<Id,Node> nodes;
 for(size_t i=0;i<count&&r.ok;++i){
  Node n;n.id=r.integer(8);n.revision=r.integer(8);auto kind=r.u8();
  if(kind>uint8_t(Kind::arrangement))return {};
  n.name=r.string();n.origin.profile=r.string();n.origin.locator=r.string();
  n.origin.native=r.blob(maxNative);n.origin.unresolved=r.boolean();
  n.asset=detail::readAsset(r,Kind(kind));
  auto id=n.id;if(!r.ok||!nodes.emplace(id,std::move(n)).second)return {};
 }
 if(!r.ok||r.pos!=r.data.size())return {};
 auto g=Graph::restore(std::move(nodes),next);if(!g)return {};
 p.graph=std::move(*g);if(!p.valid())return {};
 return p;
}
}
