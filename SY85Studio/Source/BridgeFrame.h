#pragma once
#include <cstdint>
#include <span>
namespace sy85 {
inline bool bridgeFrame(std::span<const uint8_t> b) {
 if(b.size()<3 || b.size()>4096 || b.front()!=240 || b.back()!=247)return false;
 for(std::size_t i=1;i+1<b.size();++i)if(b[i]>=128)return false;
 return true;
}
// Receive-only validation; never use this for outbound command authorization.
inline bool monitorFrame(std::span<const uint8_t> b) {
 if(bridgeFrame(b))return true;
 // Observe Start/Continue to invalidate a pending automatic Multi recall.
 // Never forward timing clock or active sensing, and never transmit these.
 if(b.size()==1&&(b[0]==0xfa||b[0]==0xfb))return true;
 if(b.empty() || b[0]<0x80 || b[0]>=0xf0)return false;
 auto kind=b[0]&0xf0;
 if(b.size()!=((kind==0xc0||kind==0xd0)?2u:3u))return false;
 for(std::size_t i=1;i<b.size();++i)if(b[i]>=128)return false;
 return true;
}
}
