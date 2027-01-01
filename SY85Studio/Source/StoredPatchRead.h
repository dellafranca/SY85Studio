#pragma once
#include "MultiDependencies.h"

namespace sy85::multi::dependencies {
// Yamaha SY85 MIDI Data Format, section 3.1.1, pp. 3-4.
// Request (2n), no length, data or checksum: only exact internal VC/PF
// addresses. This does not select a program, change mode or write memory.
inline bool readableSlot(Slot s){
 return s.bank>=0&&s.program>=0&&
  ((s.kind==Kind::voice&&s.bank<4&&s.program<63)||
   (s.kind==Kind::performance&&s.bank<2&&s.program<64));
}
inline Bytes storedRequest(Slot s,uint8_t device=0){
 if(!readableSlot(s)||device>15)return {};
 auto b=requestVoice(device);
 if(s.kind==Kind::performance){b[12]='P';b[13]='F';}
 b[28]=uint8_t(s.bank*3);b[29]=uint8_t(s.program);return b;
}
inline bool isStoredRequest(std::span<const uint8_t> b){
 if(b.size()!=31||b[2]<0x20||b[2]>0x2f||b[28]%3)return false;
 const auto kind=b[12]=='V'&&b[13]=='C'?Kind::voice:
  b[12]=='P'&&b[13]=='F'?Kind::performance:Kind::drum;
 auto expected=storedRequest({kind,b[28]/3,b[29]},uint8_t(b[2]&15));
 return !expected.empty()&&std::ranges::equal(b,expected);
}
// Quarantine ALL addressed Voice/Performance dumps from the edit-buffer
// consumer, including late replies and malformed addressed frames.
inline bool patchDumpFrame(std::span<const uint8_t> b){
 return b.size()>=34&&b[0]==0xf0&&b[1]==0x43&&b[2]<16&&b[3]==0x7a&&
  std::equal(b.begin()+6,b.begin()+14,"LM  0065")&&
  ((b[14]=='V'&&b[15]=='C')||(b[14]=='D'&&b[15]=='R')||(b[14]=='P'&&b[15]=='F'));
}
inline bool addressedPatchFrame(std::span<const uint8_t> b){return patchDumpFrame(b)&&b[30]!=127;}
inline bool matchesStoredReply(std::span<const uint8_t> b,Slot target,uint8_t device=0)noexcept{
 try{
  if(!readableSlot(target)||!addressedPatchFrame(b)||b[2]!=device||address(b)!=target)return false;
  return target.kind==Kind::voice?sy85::validSessionVoice(b):sy85::pf::layout(b);
 }catch(...){return false;}
}
inline bool missingStoredSlot(std::span<const uint8_t> archive,Slot target){
 auto idx=index(archive);return idx&&readableSlot(target)&&!idx->records.contains(target);
}
// Never replace a user backup or introduce ambiguity. A fetched record
// is stored with its actual returned address, as ordinary project metadata.
inline std::optional<Bytes> appendStoredReply(std::span<const uint8_t> archive,
 std::span<const uint8_t> reply,Slot target,uint8_t device=0){
 if(!matchesStoredReply(reply,target,device)||!missingStoredSlot(archive,target)||
    archive.size()+reply.size()>maxArchiveBytes)return {};
 Bytes next(archive.begin(),archive.end());next.insert(next.end(),reply.begin(),reply.end());
 return validArchive(next)?std::optional<Bytes>(std::move(next)):std::nullopt;
}
}
