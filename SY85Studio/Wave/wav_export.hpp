#pragma once
#include "sds_receive.hpp"
#include <cmath>
namespace sy85::sds {
// PCM-only export; loop metadata intentionally not translated until verified.
inline Bytes wav(const Receiver& r){
 const auto& pcm=r.samples(); const auto rate=uint32_t(std::llround(1e9/r.metadata().period));
 Bytes b; auto tag=[&](const char* s){b.insert(b.end(),s,s+4);}; auto le=[&](uint32_t n,unsigned count){for(unsigned i=0;i<count;++i)b.push_back(uint8_t(n>>(8*i)));};
 const auto size=uint32_t(pcm.size()*2); b.reserve(44+size);
 tag("RIFF");le(36+size,4);tag("WAVE");tag("fmt ");le(16,4);le(1,2);le(1,2);le(rate,4);le(rate*2,4);le(2,2);le(16,2);tag("data");le(size,4);for(auto s:pcm)le(uint16_t(s),2);return b;
}
}
