#pragma once
#include "sds.hpp"
#include <span>
#include <algorithm>
namespace sy85::sds {
// Offline construction only. No hardware address or write permission inferred.
inline Bytes encodeHeader(unsigned device,unsigned sample,unsigned period,unsigned length){
 if(device>=127||sample>16383||!period||period>0x1fffff||!length||length>0x1fffff)throw std::invalid_argument("SDS header range");
 Bytes b{240,126,uint8_t(device),1,uint8_t(sample&127),uint8_t(sample>>7),16};
 auto put=[&](unsigned v){for(int i=0;i<3;++i)b.push_back(uint8_t((v>>(7*i))&127));};
 put(period);put(length);put(0);put(0);b.push_back(127);b.push_back(247);return b;
}
inline Bytes encodePacket(unsigned device,unsigned sequence,std::span<const int16_t> pcm){
 if(device>=127||sequence>127||pcm.empty()||pcm.size()>40)throw std::invalid_argument("SDS packet range");
 Bytes b(127,0);b[0]=240;b[1]=126;b[2]=uint8_t(device);b[3]=2;b[4]=uint8_t(sequence);b[126]=247;
 for(size_t i=0;i<40;++i){unsigned u=unsigned(int(i<pcm.size()?pcm[i]:0)+32768);b[5+3*i]=uint8_t(u>>9);b[6+3*i]=uint8_t((u>>2)&127);b[7+3*i]=uint8_t((u&3)<<5);}
 for(size_t i=1;i<125;++i)b[125]^=b[i];return b;
}
}
