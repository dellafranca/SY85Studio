#pragma once
#include "HierarchyView.h"

namespace sy85::studio {
// Workspace selection is independent of device mode and transport authority.
// Only actual project roots and the known legacy edit-buffer roots are listed;
// a dependency Instrument is reached through its referencing track.
enum class WorkspaceRootType { arrangement, instrument, sound };
struct WorkspaceRoot {
 Id id=none;
 WorkspaceRootType type=WorkspaceRootType::instrument;
 std::string name, locator;
 bool operator==(const WorkspaceRoot&)const=default;
};
inline std::vector<WorkspaceRoot> workspaceRoots(const Project& p){
 std::vector<WorkspaceRoot> result;
 std::set<Id> referenced;
 for(const auto& [id,node]:p.graph.nodes())for(auto edge:edges(node.asset))referenced.insert(edge.target);
 for(const auto& [id,node]:p.graph.nodes()){
  auto kind=node.kind();
  if(kind!=Kind::arrangement&&kind!=Kind::instrument)continue;
  const auto& locator=node.origin.locator;
  const bool voice=locator=="v1 Voice instrument";
  const bool singleSound=voice||locator.find("Single-sound instrument | ")!=std::string::npos;
  const bool performance=locator.starts_with("v1 Performance snapshot");
  if(kind==Kind::instrument&&id!=p.active&&!voice&&!performance&&referenced.contains(id))continue;
  result.push_back({id,kind==Kind::arrangement?WorkspaceRootType::arrangement:
   singleSound?WorkspaceRootType::sound:WorkspaceRootType::instrument,node.name,locator});
 }
 std::stable_sort(result.begin(),result.end(),[](const auto& a,const auto& b){return a.type<b.type;});
 return result;
}
inline const char* workspaceRootLabel(WorkspaceRootType type){
 switch(type){
 case WorkspaceRootType::arrangement:return "Arrangement";
 case WorkspaceRootType::instrument:return "Instrument";
 case WorkspaceRootType::sound:return "Sound";
 }
 return "Asset";
}
inline bool sameWorkspaceRoot(const WorkspaceRoot& a,const WorkspaceRoot& b){
 if(a.type!=b.type)return false;
 // Each legacy state has at most one of each native edit-buffer root.
 // IDs are local to one graph and can shift when a new snapshot arrives.
 if(a.locator.starts_with("v1 ")&&a.locator==b.locator)return true;
 return a.id==b.id&&a.name==b.name&&a.locator==b.locator;
}
inline std::optional<WorkspaceRoot> currentWorkspaceRoot(const Project& p){
 const auto roots=workspaceRoots(p);
 for(const auto& r:roots)if(r.id==p.active)return r;
 return {};
}
inline bool selectWorkspaceRoot(Project& p,Id id){
 const auto roots=workspaceRoots(p);
 if(std::none_of(roots.begin(),roots.end(),[&](const auto& r){return r.id==id;}))return false;
 p.active=id;return true;
}
inline Id refreshedWorkspaceRoot(const Project& next,const std::optional<WorkspaceRoot>& pinned){
 const auto roots=workspaceRoots(next);
 if(pinned)for(const auto& r:roots)if(sameWorkspaceRoot(r,*pinned))return r.id;
 for(const auto& r:roots)if(r.id==next.active)return r.id;
 return roots.empty()?none:roots.front().id;
}
}
