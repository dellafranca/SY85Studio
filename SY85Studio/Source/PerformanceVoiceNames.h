#pragma once
#include "Performance.h"
#include "FactoryDirectory.h"
#include <string>
namespace sy85::pf {
inline const patches::FactorySlot* factoryVoiceAt(int bank,int program){
 for(const auto& s:patches::factory)if(!s.performance&&!s.drum&&s.bank==bank&&s.program==program)return &s;
 return nullptr;
}
// The 110S restore uses 00:10..13 where the other factory set uses
// 00:00..03. This is a directory lookup only. Never normalise the wire bytes.
inline int directoryBank(std::span<const uint8_t> raw,int layer){
 if(layer<0||layer>=4||!layout(raw))return -1;
 const auto i=layerOffset(layer);
 const int low=raw[i+1];
 if(raw[i]!=0)return -1;
 if(low<=3)return low;
 return low>=0x10&&low<=0x13 ? low-0x10 : -1;
}
// Presentation only: both observed encodings share the same four displayed
// bank choices. Unknown encodings keep their distinct read-only menu item.
inline int displayedBankId(std::span<const uint8_t> raw,int layer){
 if(layer<0||layer>=4||!layout(raw))return 0;
 const int bank=directoryBank(raw,layer);
 return bank>=0?bank+1:100;
}
// Selecting the already displayed bank must not implicitly replace its raw
// encoding. A different bank is an intentional assignment via the existing
// guarded editor path. No change to the underlying codec or proof rules.
inline Bytes selectDisplayedBank(std::span<const uint8_t> raw,int layer,int id){
 if(!assignableBank(raw,layer)||id<1||id>4)throw std::invalid_argument("Unsupported bank assignment");
 if(id==displayedBankId(raw,layer))return Bytes(raw.begin(),raw.end());
 return selectInternalBank(raw,layer,id);
}
// Factory reference only: internal hardware slots may have been overwritten.
inline const patches::FactorySlot* layerFactoryVoice(std::span<const uint8_t> raw,int layer){
 const int bank=directoryBank(raw,layer);
 return bank<0?nullptr:factoryVoiceAt(bank,raw[layerOffset(layer)+3]);
}
inline std::string hexByte(uint8_t b){constexpr char hex[]="0123456789ABCDEF";return {hex[b>>4],hex[b&15]};}
inline std::string layerBankBytes(std::span<const uint8_t> raw,int layer){
 if(layer<0||layer>=4||!layout(raw))return {};
 auto i=layerOffset(layer);
 return hexByte(raw[i])+":"+hexByte(raw[i+1]);
}
inline std::string slotLabel(int program){
 if(program<0||program>62)return {};
 return std::string(1,char('A'+program/8))+std::to_string(program%8+1);
}
inline std::string layerReferenceDiagnostic(std::span<const uint8_t> raw,int layer){
 if(layer<0||layer>=4||!layout(raw))return {};
 auto i=layerOffset(layer);
 return std::string("Layer ")+char('A'+layer)+" bank "+layerBankBytes(raw,layer)+
   " voice "+hexByte(raw[i+2])+":"+hexByte(raw[i+3])+" ("+slotLabel(raw[i+3])+")"+
   (internalBank(raw,layer)?" internal":directoryBank(raw,layer)>=0?" 110S factory reference (explicit assignment only)":" unresolved (read only)");
}
}
