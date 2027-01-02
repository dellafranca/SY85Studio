#pragma once
#include "Multi.h"
namespace sy85::multi {
using SongSnapshots=std::array<Bytes,songs>;
using SongNames=std::array<std::optional<std::string>,songs>;
// Catalogues names and read-only snapshots, never grants authority to edit a currently selected
// Song. Every reply must match the requested device, slot and timeout.
class SongCatalog {
 SongNames names{};
 SongSnapshots snapshots_{};
 int cursor=-1;
 bool missingOnly=false;
 uint64_t due=0,deadline=0;
public:
 const SongNames& entries()const noexcept{return names;}
 const SongSnapshots& snapshots()const noexcept{return snapshots_;}
 bool active()const noexcept{return cursor>=0;}
 int index()const noexcept{return cursor;}
 void clear(){cancel();names={};snapshots_={};}
 bool complete()const{return std::all_of(names.begin(),names.end(),[](const auto& n){return n.has_value();});}
 void begin(uint64_t now,bool onlyMissing=false){
  cancel();missingOnly=onlyMissing;
  if(!onlyMissing){names={};snapshots_={};}cursor=0;due=now;
  advanceKnown();
 }
 void advanceKnown(){
  if(missingOnly)while(cursor>=0&&cursor<songs&&names[cursor])++cursor;
  if(cursor==songs)cancel();
 }
 void cancel(){cursor=-1;deadline=due=0;}
 uint64_t quarantine(uint64_t now)const noexcept{return active()?std::max(now+200,deadline?deadline+100:0):now;}
 std::optional<int> next(uint64_t now)const noexcept{
  if(active()&&!deadline&&now>=due)return cursor;
  return {};
 }
 bool sent(int slot,uint64_t now){
  if(next(now)!=slot)return false;
  deadline=now+3000;return true;
 }
 bool expired(uint64_t now)const noexcept{return active()&&deadline&&now>deadline;}
 // Only the addressed name is consumed. Unmapped mixer bytes cannot
 // prevent listing a structurally valid Song, nor grant mixer authority.
 static bool nameFrame(std::span<const uint8_t> b)noexcept{
  if(b.size()!=wireSize||b[2]!=0||b[30]!=0||b[31]>=songs)return false;
  try{auto f=decode(b);return f.size()==1&&f[0].checksum&&f[0].count&&f[0].kind=="MU";}catch(...){return false;}
 }
 bool capture(std::span<const uint8_t> b){
  if(!nameFrame(b))return false;
  std::string name;
  for(int i=0;i<8;++i){auto c=b[nameOffset+i];name+=c>=32&&c<127?char(c):' ';}
  while(!name.empty()&&name.back()==' ')name.pop_back();
  auto first=name.find_first_not_of(' ');if(first!=std::string::npos)name.erase(0,first);
  names[b[31]]=std::move(name);
  snapshots_[b[31]]=Bytes(b.begin(),b.end());
  return true;
 }
 bool receive(std::span<const uint8_t> b,uint64_t now){
  if(!active()||!deadline||now>deadline||!nameFrame(b)||b[31]!=cursor||!capture(b))return false;
  deadline=0;
  ++cursor;advanceKnown();
  if(active())due=now+200;
  return true;
 }
};
}
