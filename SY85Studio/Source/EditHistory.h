#pragma once
#include <vector>
#include <cstdint>
#include <cstddef>
#include <algorithm>
namespace sy85 {
// Editor-local, bounded exact-snapshot history. Only successful explicit
// UI edits are recorded; no host automation, incoming packets or audition.
class EditHistory {
public:
 using Bytes=std::vector<uint8_t>;
 struct Entry {Bytes before,after;bool liveSafe;};
private:
 std::vector<Entry> entries;
 size_t cursor=0;
 bool grouping=false,groupHasEdit=false;
 uint64_t epoch=0;
public:
 void clear(){entries.clear();cursor=0;grouping=groupHasEdit=false;}
 void begin(){grouping=true;groupHasEdit=false;}
 void end(){grouping=groupHasEdit=false;}
 bool inGesture()const{return grouping;}
 bool record(const Bytes& before,const Bytes& after,uint64_t e,bool safe){
  if(before.empty()||before.size()!=after.size()||before==after)return false;
  if(!entries.empty()&&(epoch!=e||(cursor?entries[cursor-1].after:entries.front().before)!=before))clear();
  epoch=e;
  entries.erase(entries.begin()+cursor,entries.end());
  if(grouping&&groupHasEdit&&cursor){
   auto& last=entries.back();last.after=after;last.liveSafe=last.liveSafe&&safe;
   if(last.before==last.after){entries.pop_back();--cursor;groupHasEdit=false;}
  }else{
   entries.push_back({before,after,safe});++cursor;groupHasEdit=grouping;
   if(entries.size()>64){entries.erase(entries.begin());--cursor;}
  }
  return true;
 }
 bool can(const Bytes& current,uint64_t e,bool redo)const{
  if(grouping||epoch!=e)return false;
  if(redo)return cursor<entries.size()&&entries[cursor].before==current;
  return cursor>0&&entries[cursor-1].after==current;
 }
 template<class Apply>bool step(const Bytes& current,uint64_t e,bool redo,Apply apply){
  if(!can(current,e,redo))return false;
  const auto entry=entries[redo?cursor:cursor-1];
  const auto oldCursor=cursor;
  if(!apply(current,redo?entry.after:entry.before,entry.liveSafe))return false;
  if(cursor!=oldCursor||!can(redo?entry.before:entry.after,e,redo))return true; // context invalidated by callback
  if(redo)++cursor;else --cursor;
  return true;
 }
};
}
