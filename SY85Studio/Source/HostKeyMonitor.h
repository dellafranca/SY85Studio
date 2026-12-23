#pragma once
#include "KeyMonitorPacket.h"
#include <string_view>
namespace sy85 {
// An OSC message from the optional Max for Live tap, on a separate loopback
// socket. Address /sy85/keys, 16 bitmap bytes and one note event integer.
inline constexpr int hostKeyPort=45887;
inline constexpr std::string_view hostKeyAddress="/sy85/keys";
inline constexpr size_t hostKeyPacketSize=12+20+17*4;
inline std::optional<KeyMonitorSnapshot> parseHostKeys(std::span<const uint8_t> b){
 if(b.size()!=hostKeyPacketSize)return {};
 for(size_t i=0;i<hostKeyAddress.size();++i)if(b[i]!=uint8_t(hostKeyAddress[i]))return {};
 for(size_t i=hostKeyAddress.size();i<12;++i)if(b[i])return {};
 if(b[12]!=',')return {};
 for(size_t i=13;i<30;++i)if(b[i]!='i')return {};
 if(b[30]||b[31])return {};
 auto get=[&](size_t j){size_t i=32+4*j;return (uint32_t(b[i])<<24)|(uint32_t(b[i+1])<<16)|(uint32_t(b[i+2])<<8)|b[i+3];};
 KeyMonitorSnapshot out;
 for(size_t j=0;j<16;++j){
  auto v=get(j);if(v>255)return {};
  for(size_t k=0;k<8;++k)out.keys[j*8+k]=(v&(1u<<k))!=0;
 }
 out.event=get(16);
 if(out.event>0x7fffffffu || (out.event&&!(out.event&128u)))return {};
 return out;
}
}
