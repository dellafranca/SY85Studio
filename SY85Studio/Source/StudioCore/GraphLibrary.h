#pragma once
#include "Sy85Dependencies.h"
#include "../PatchLibrary.h"

namespace sy85::studio {
struct LibraryImport {
 size_t patches=0,duplicates=0,skipped=0,ambiguousSlots=0,newAssets=0;
 std::vector<Id> instruments;
};
// A local librarian bank is an independent address scope. Never reinterpret
// its addresses as the current device or merge it with an originalV1 backup.
inline std::optional<LibraryImport> importLibraryBank(Graph& graph,const sy85::library::Bank& bank){
 try{
  auto label=sy85::library::checkedName(bank.name);
  if(bank.entries.empty()||bank.entries.size()>sy85::library::maxEntries)return {};
  LibraryImport report;
  dep::Index index;
  size_t bytes=0;
  // Exact repeated frames within this bank count once. Distinct records at
  // one native address are deliberately preserved as ambiguous candidates.
  std::set<Bytes> seen;
  std::vector<const Bytes*> records;
  for(const auto& entry:bank.entries){
   const auto& raw=entry.raw;
   if(raw.size()>sy85::library::maxBytes-bytes)return {};
   bytes+=raw.size();
   // Revalidate entries (even programmatic callers); do not trust display fields.
   (void)sy85::library::inspect(raw);
   auto slot=dep::address(raw);
   if(!slot&&!sy85::validSessionVoice(raw)&&!sy85::pf::layout(raw)){++report.skipped;continue;}
   if(!seen.insert(raw).second){++report.duplicates;continue;}
   if(slot){index.records[*slot].push_back(raw);++index.count;}
   records.push_back(&raw);
  }
  for(const auto& [slot,candidates]:index.records)if(candidates.size()>1)++report.ambiguousSlots;
  if(records.empty())return report;
  Graph staged=graph;
  Sy85Dependencies resolver(staged,index,"Library bank: "+label);
  for(auto record:records)report.instruments.push_back(resolver.importLibraryPatch(*record));
  report.patches=records.size();
  report.newAssets=staged.nodes().size()-graph.nodes().size();
  graph=std::move(staged);
  return report;
 }catch(const std::exception&){return {};}
}
// Contextual, case-insensitive multi-word search across native provenance,
// name, asset ID and kind. Assignments are still explicit graph transactions.
inline std::vector<Id> searchLibraryAssets(const Graph& graph,Kind kind,std::string_view query){
 std::vector<Id> result;
 for(const auto& [id,n]:graph.nodes())if(n.kind()==kind){
  auto searchable=std::string("#")+std::to_string(id)+" "+n.name+" "+n.origin.locator+" "+n.origin.profile+
   (kind==Kind::instrument?" Instrument":kind==Kind::sound?" Sound":" Asset")+
   (n.origin.unresolved?" incomplete":"");
  if(sy85::library::matches(searchable,query))result.push_back(id);
 }
 return result;
}
}
