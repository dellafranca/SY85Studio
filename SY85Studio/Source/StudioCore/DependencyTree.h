#pragma once
#include "AssetGraph.h"
#include <sstream>

namespace sy85::studio {
struct DependencyRow {
 Id id=none;
 std::string title,detail;
 bool unresolved=false;
 std::vector<DependencyRow> children;
};
inline const char* kindName(Kind kind){
 switch(kind){
 case Kind::sample:return "Sample";
 case Kind::waveform:return "Waveform";
 case Kind::sound:return "Sound";
 case Kind::instrument:return "Instrument";
 case Kind::arrangement:return "Arrangement";
 }
 return "Asset";
}
// Read-only projection. Repeated references deliberately show the same ID,
// never a new asset. No dependency lookup or device access happens here.
inline std::optional<DependencyRow> dependencyTree(const Project& p){
 if(!p.valid()||!p.active)return {};
 std::map<Id,size_t> references;
 for(const auto& [id,node]:p.graph.nodes())for(auto e:edges(node.asset))++references[e.target];
 auto visit=[&](auto&& self,Id id,std::string prefix)->DependencyRow{
  const auto& n=*p.graph.find(id);
  DependencyRow r;
  r.id=id;r.title=std::move(prefix)+kindName(n.kind())+" #"+std::to_string(id)+" | "+n.name;
  if(references[id]>1)r.title+=" [shared x"+std::to_string(references[id])+"]";
  r.detail=n.origin.locator;
  r.unresolved=n.origin.unresolved;
  for(auto e:edges(n.asset)){
   std::string label;
   if(auto a=std::get_if<Arrangement>(&n.asset)){
    const auto& t=a->tracks[e.position];
    label="Part "+std::to_string(e.position+1)+(t.enabled?" [ON]":" [OFF]")+" | level "+std::to_string(t.volume)+" | ";
   }else if(auto i=std::get_if<Instrument>(&n.asset)){
    const auto& l=i->layers[e.position];
    label="Layer "+std::string(1,char('A'+e.position))+(l.enabled?" [ON]":" [OFF]")+" | key "+
      std::to_string(l.low)+"-"+std::to_string(l.high)+", vel "+std::to_string(l.velocityLow)+"-"+std::to_string(l.velocityHigh)+" | ";
   }else if(auto w=std::get_if<Waveform>(&n.asset)){
    const auto& z=w->zones[e.position];
    label="Zone "+std::to_string(e.position+1)+" | key "+std::to_string(z.low)+"-"+std::to_string(z.high)+" | ";
   }
   r.children.push_back(self(self,e.target,std::move(label)));
  }
  return r;
 };
 return visit(visit,p.active,{});
}
inline std::string dependencyTreeText(const DependencyRow& root){
 std::ostringstream out;
 out<<"SY85 Studio | Local dependency snapshot\n"
       "Read-only. Archived candidates are NOT verified hardware contents.\n"
       "Identical asset IDs denote shared project assets. PCM and native sample zones are not inferred.\n\n";
 auto visit=[&](auto&& self,const DependencyRow& row,size_t depth)->void{
  out<<std::string(depth*2,' ')<<row.title;
  if(row.unresolved)out<<" [incomplete]";
  if(!row.detail.empty())out<<" | "<<row.detail;
  out<<"\n";
  for(const auto& child:row.children)self(self,child,depth+1);
 };
 visit(visit,root,0);
 return out.str();
}
}
