#pragma once
#include "SessionVoice.h"
#include "Performance.h"
#include "WaveformCatalog.h"
#include "PatchDescription.h"
#include <array>
#include <limits>
#include <string_view>
namespace sy85::library {
using Bytes=std::vector<uint8_t>;
inline constexpr size_t maxBytes=16*1024*1024,maxEntries=8192,maxBanks=128,maxName=120;
inline std::string printable(std::string s){
 for(auto& c:s)if(static_cast<unsigned char>(c)<32||static_cast<unsigned char>(c)>126)c=' ';
 const auto a=s.find_first_not_of(' ');if(a==std::string::npos)return {};
 return s.substr(a,s.find_last_not_of(' ')-a+1);
}
inline std::string kindName(std::string_view k){
 if(k=="VC")return "Voice";if(k=="PF")return "Performance";if(k=="DR")return "Drum voice";
 if(k=="MU")return "Multi";if(k=="SY")return "System";if(k=="SQ")return "Sequence";
 return "Other ("+std::string(k)+")";
}
struct Entry {
 Bytes raw;
 std::string name,kind,address,wave,status;
 bool editable=false;
};
inline Entry inspect(std::span<const uint8_t> b){
 // Parse the already-delimited frame through the existing Yamaha codec. Archive
 // checksum/count exceptions exactly, never stage them. Foreign SysEx files are
 // refused transactionally rather than silently discarded.
 auto frames=decode(b);
 if(frames.size()!=1||b[2]>=16)throw std::runtime_error("Not an SY85 bulk-dump frame");
 auto& f=frames.front();
 Entry e; e.raw.assign(b.begin(),b.end());e.kind=kindName(f.kind);
 e.name=printable(f.name);
 if(f.kind=="MU"&&b.size()>113)e.name=printable(std::string(b.begin()+105,b.begin()+113));
 if(e.name.empty())e.name=e.kind;
 if(b.size()>33)e.address=b[30]==127&&b[31]==0?"Edit buffer":std::to_string(b[30])+":"+std::to_string(b[31]);
 else e.address="-";
 e.editable=(f.kind=="VC"&&validSessionVoice(b))||pf::layout(b);
 if(!f.checksum||!f.count)e.status="Archive only: "+std::string(!f.checksum?"checksum ":"")+std::string(!f.count?"length":"exception");
 else if(e.editable)e.status=f.kind=="PF"?"Performance editable locally":"Editable";
 else if(f.kind=="VC")e.status="Archive only: "+std::to_string(b.size())+"-byte voice";
 else if(f.kind=="PF")e.status="Archive only: "+std::to_string(b.size())+"-byte performance";
 else e.status="Archive only";
 if(f.kind=="VC"&&(b.size()==239||b.size()==240)&&f.checksum&&f.count){
  int n=b[waves::msOffset]*128+b[waves::lsOffset];
  if((b[waves::bankOffset]&3)==0&&n>=1&&n<=244)e.wave="P"+waves::number(n)+" "+std::string(waves::names[n]);
 }
 return e;
}
inline std::vector<Entry> parseBank(std::span<const uint8_t> b){
 if(b.size()>maxBytes)throw std::runtime_error("SYX exceeds 16 MiB");
 std::vector<Entry> result;
 for(size_t pos=0;pos<b.size();){
  if(b[pos]!=0xf0)throw std::runtime_error("Unexpected byte outside SysEx frame");
  auto end=std::find(b.begin()+pos+1,b.end(),uint8_t(0xf7));
  if(end==b.end())throw std::runtime_error("Truncated SysEx frame");
  auto size=size_t(end-(b.begin()+pos))+1;
  if(result.size()>=maxEntries)throw std::runtime_error("Too many frames");
  result.push_back(inspect(b.subspan(pos,size)));pos+=size;
 }
 return result;
}
struct Bank {std::string name;std::vector<Entry> entries;};
struct Row {size_t bank,entry;bool operator==(const Row&)const=default;};
inline Bytes exportBank(const Bank& bank){
 Bytes out;for(const auto& e:bank.entries)out.insert(out.end(),e.raw.begin(),e.raw.end());return out;
}
inline bool matches(std::string_view s,std::string_view query){
 auto hay=waves::lower(s),q=waves::lower(query);
 for(size_t i=0;i<q.size();){
  i=q.find_first_not_of(" \t\r\n",i);if(i==std::string::npos)break;
  auto end=q.find_first_of(" \t\r\n",i);if(hay.find(q.substr(i,end-i))==std::string::npos)return false;
  if(end==std::string::npos)break;i=end;
 }
 return true;
}
inline std::string checkedName(std::string name){
 if(name.empty()||name.size()>maxName||name.find_first_of("\r\n\0",0,3)!=std::string::npos)
  throw std::runtime_error("Bank name must be 1-120 bytes, without line breaks");
 return name;
}
class Collection {
 std::vector<Bank> banks_;
 void checkCapacity(size_t addBanks,size_t count,size_t bytes)const{
  if(addBanks>maxBanks-banks_.size()||count>maxEntries-entryCount()||bytes>maxBytes-byteCount())throw std::runtime_error("Library limit reached (128 banks, 8192 frames, 16 MiB)");
 }
 std::string uniqueName(std::string name)const{
  name=checkedName(std::move(name));auto base=name;
  for(unsigned n=2;std::any_of(banks_.begin(),banks_.end(),[&](const Bank& b){return b.name==name;});++n){
   auto suffix=" ("+std::to_string(n)+")";name=(base.size()+suffix.size()<=maxName?base:"Bank")+suffix;
  }return name;
 }
public:
 const std::vector<Bank>& banks()const{return banks_;}
 size_t entryCount()const{size_t n=0;for(auto& b:banks_)n+=b.entries.size();return n;}
 size_t byteCount()const{size_t n=0;for(auto& b:banks_)for(auto& e:b.entries)n+=e.raw.size();return n;}
 const Entry& at(Row r)const{return banks_.at(r.bank).entries.at(r.entry);}
 size_t create(std::string name){checkCapacity(1,0,0);banks_.push_back({uniqueName(std::move(name)),{}});return banks_.size()-1;}
 size_t import(std::string name,std::span<const uint8_t> raw){
  auto entries=parseBank(raw);if(entries.empty())throw std::runtime_error("Empty SYX");
  checkCapacity(1,entries.size(),raw.size());banks_.push_back({uniqueName(std::move(name)),std::move(entries)});return banks_.size()-1;
 }
 void add(size_t bank,std::span<const uint8_t> raw){
  auto& target=banks_.at(bank);checkCapacity(0,1,raw.size());auto entry=inspect(raw);target.entries.push_back(std::move(entry));
 }
 void copy(Row row,size_t bank){auto raw=at(row).raw;add(bank,raw);}
 void remove(Row row){auto& e=banks_.at(row.bank).entries;if(row.entry>=e.size())throw std::out_of_range("Patch row");e.erase(e.begin()+row.entry);}
 std::vector<Row> search(std::string_view query,int bank=-1)const{
  std::vector<Row> rows;
  for(size_t i=0;i<banks_.size();++i)if(bank<0||size_t(bank)==i)
   for(size_t j=0;j<banks_[i].entries.size();++j){const auto& e=banks_[i].entries[j];
    if(matches(banks_[i].name+" "+e.name+" "+e.kind+" "+(e.editable||!e.wave.empty()?patches::category(e.name):"")+" "+e.wave+" "+e.address+" "+e.status,query))rows.push_back({i,j});}
  return rows;
 }
 // Library persistence is separate from Live project state. Length-delimited,
 // versioned local format: magic, bank count, then name + exact raw bank.
 inline static constexpr std::array<uint8_t,8> magic{'S','Y','8','5','L','I','B',1};
 static constexpr size_t maxCollectionBytes=maxBytes+maxBanks*(maxName+8)+12;
 Bytes serialize()const{
  Bytes out(magic.begin(),magic.end());
  auto u32=[&](size_t n){for(int i=0;i<4;++i)out.push_back(uint8_t(n>>(8*i)));};
  u32(banks_.size());
  for(auto& b:banks_){auto raw=exportBank(b);u32(b.name.size());out.insert(out.end(),b.name.begin(),b.name.end());u32(raw.size());out.insert(out.end(),raw.begin(),raw.end());}
  return out;
 }
 static Collection deserialize(std::span<const uint8_t> raw){
  if(raw.size()<12||raw.size()>maxCollectionBytes||!std::equal(magic.begin(),magic.end(),raw.begin()))throw std::runtime_error("Unsupported library file");
  size_t pos=8;
  auto u32=[&](){if(raw.size()-pos<4)throw std::runtime_error("Truncated library");uint32_t n=0;for(int i=0;i<4;++i)n|=uint32_t(raw[pos++])<<(8*i);return n;};
  auto take=[&](size_t n){if(n>raw.size()-pos)throw std::runtime_error("Truncated library");auto part=raw.subspan(pos,n);pos+=n;return part;};
  Collection result;auto n=u32();if(n>maxBanks)throw std::runtime_error("Too many banks");
  for(uint32_t i=0;i<n;++i){
   auto len=u32();if(!len||len>maxName)throw std::runtime_error("Invalid bank name");
   auto chars=take(len);auto name=checkedName(std::string(chars.begin(),chars.end()));
   auto data=take(u32());auto entries=parseBank(data);
   result.checkCapacity(1,entries.size(),data.size());result.banks_.push_back({result.uniqueName(std::move(name)),std::move(entries)});
  }
  if(pos!=raw.size())throw std::runtime_error("Trailing library bytes");
  return result;
 }
 void merge(const Collection& other){
  checkCapacity(other.banks_.size(),other.entryCount(),other.byteCount());
  if(this==&other){auto clone=other;merge(clone);return;}
  // Transactional: build new collection and replace only on success.
  auto next=*this;for(auto& b:other.banks_)next.banks_.push_back({next.uniqueName(b.name),b.entries});*this=std::move(next);
 }
};
}
