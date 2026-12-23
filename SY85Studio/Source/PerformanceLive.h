#pragma once
#include "Performance.h"
#include <optional>
namespace sy85::pf {
// Yamaha SY85 MIDI Data Format pp. 3, 8-9. Only the documented subset
// already represented by the editor's lossless bulk layout is writable.
// Algorithms/routing are excluded: changing them may reset dependent bytes.
struct LiveField {uint8_t subgroup,number;size_t offset;uint8_t width;int min,max;};
inline constexpr auto liveFields=[]{
 std::array<LiveField,51> a{};size_t k=0;
 for(auto s:std::array<LiveField,7>{{{0,59,115,1,0,127},{0,18,66,1,0,100},{0,19,67,1,0,100},
  {0,28,92,1,0,100},{0,29,93,1,0,100},{0,30,94,1,0,100},{0,31,95,1,0,100}}})a[k++]=s;
 for(uint8_t l=1;l<=4;++l){auto i=layerOffset(l-1);
  for(auto s:std::array<LiveField,11>{{{l,0,i,2,0,3},{l,1,i+2,2,0,190},{l,2,i+4,1,0,127},
   {l,3,i+5,1,0,63},{l,4,i+6,1,1,127},{l,5,i+7,1,1,63},{l,7,i+9,1,0,127},
   {l,9,i+12,1,0,127},{l,10,i+13,1,0,127},{l,11,i+14,1,1,127},{l,12,i+15,1,1,127}}})a[k++]=s;
 }return a;
}();
inline bool allowedValue(const LiveField& f,int v){
 return v>=f.min&&v<=f.max&&(!(f.subgroup&&f.number==1)||(v&127)<=62);
}
inline int wireValue(std::span<const uint8_t> b,const LiveField& f){
 return f.width==2?128*b[f.offset]+b[f.offset+1]:b[f.offset];
}
inline void putWire(Bytes& b,const LiveField& f,int v){
 if(f.width==2){b[f.offset]=uint8_t(v/128);b[f.offset+1]=uint8_t(v%128);}
 else b[f.offset]=uint8_t(v);
}
inline bool performanceParameter(std::span<const uint8_t> b,uint8_t device=0){
 return b.size()==11&&b[0]==0xf0&&b[1]==0x43&&b[2]==(0x10|device)&&b[3]==0x29&&b[4]==1&&b[10]==0xf7;
}
struct LiveMessage {size_t field;int value;};
inline std::optional<LiveMessage> parseLive(std::span<const uint8_t> b,uint8_t device=0){
 if(device>15||!performanceParameter(b,device)||b[6]!=0||b[8]>127||b[9]>127)return {};
 for(size_t k=0;k<liveFields.size();++k){auto f=liveFields[k];int v=b[8]*128+b[9];
  if(f.subgroup==b[5]&&f.number==b[7]&&allowedValue(f,v))return LiveMessage{k,v};
 }return {};
}
inline Bytes livePacket(size_t k,int v,uint8_t device=0){
 if(k>=liveFields.size()||device>15||!allowedValue(liveFields[k],v))return {};
 auto f=liveFields[k];return {0xf0,0x43,uint8_t(0x10|device),0x29,1,f.subgroup,0,f.number,uint8_t(v/128),uint8_t(v%128),0xf7};
}
// All local changes must be expressible in this subset (including old packed
// values). Unknown/unsupported bytes are never cleared to make a message fit.
inline bool liveDifference(std::span<const uint8_t> before,std::span<const uint8_t> after){
 if(!layout(before)||!layout(after)||aliasAssignmentEdit(before,after))return false;
 Bytes check(before.begin(),before.end());
 for(auto f:liveFields){auto old=wireValue(before,f),v=wireValue(after,f);if(old==v)continue;
  if(!allowedValue(f,old)||!allowedValue(f,v))return false;
  putWire(check,f,v);
 }
 checksum(check);return std::equal(check.begin(),check.end(),after.begin(),after.end());
}
// Message-thread coalescer, guarded by caller's session lock. Shadow means
// last accepted transport submission, not a hardware acknowledgement.
class LiveStream {
 Bytes shadow;
 size_t cursor=0;
public:
 bool settled(const Bytes& b)const{return active()&&shadow==b;}
 bool active()const{return !shadow.empty();}
 void disarm(){shadow.clear();cursor=0;}
 bool arm(std::span<const uint8_t> raw){disarm();if(!layout(raw))return false;shadow.assign(raw.begin(),raw.end());return true;}
 void edited(std::span<const uint8_t> old,std::span<const uint8_t> next){if(active()&&!liveDifference(old,next))disarm();}
 template<class Send>size_t flush(std::span<const uint8_t> target,size_t budget,Send send){
  if(!active()||!budget)return 0;
  if(!liveDifference(shadow,target)){disarm();return 0;}
  size_t count=0,scanned=0;
  while(scanned++<liveFields.size()&&count<budget){
   size_t k=cursor;cursor=(cursor+1)%liveFields.size();auto f=liveFields[k];int v=wireValue(target,f);
   if(v==wireValue(shadow,f))continue;
   Bytes next=shadow;putWire(next,f,v);checksum(next);
   if(!layout(next))continue; // paired key/velocity limits: send legal sibling first
   auto packet=livePacket(k,v);
   if(packet.empty()||!send(packet)){disarm();break;}
   shadow=std::move(next);++count;
  }
  return count;
 }
 enum class Rx {ignored,accepted,conflict};
 Rx receive(Bytes& target,std::span<const uint8_t> frame,uint8_t device=0){
  if(!active()||!performanceParameter(frame,device))return Rx::ignored;
  auto m=parseLive(frame,device);
  if(!m||!layout(target)){disarm();return Rx::conflict;}
  auto f=liveFields[m->field];int old=wireValue(shadow,f),local=wireValue(target,f),v=m->value;
  if(!allowedValue(f,old)||!allowedValue(f,local)){disarm();return Rx::conflict;}
  if(local!=old){
   if(v==old)return Rx::ignored; // stale echo while local edit awaits submission
   if(v!=local){disarm();return Rx::conflict;}
  }
  if(v==local&&v==old)return Rx::ignored;
  auto a=target,b=shadow;putWire(a,f,v);putWire(b,f,v);checksum(a);checksum(b);
  if(!layout(a)||!layout(b)){disarm();return Rx::conflict;}
  target=std::move(a);shadow=std::move(b);return Rx::accepted;
 }
};
}
