#pragma once
#include <cstdint>
#include <vector>
#include <span>
#include <stdexcept>
#include <string_view>
namespace sy85 {
struct Wave1 { unsigned rootCandidate; std::vector<int16_t> pcm; std::vector<uint8_t> original; };
inline Wave1 readCandidate(std::span<const uint8_t> b) {
 if(b.size()<1024 || std::string_view(reinterpret_cast<const char*>(b.data()),10)!="SY80 WAVE1") throw std::runtime_error("WAVE1 signature");
 size_t n=1+((size_t(b[31])<<16)|(size_t(b[32])<<8)|b[33]);
 if(n>(b.size()-1024)/2) throw std::runtime_error("truncated candidate PCM");
 Wave1 w{b[18],{}, {b.begin(),b.end()}}; w.pcm.reserve(n);
 for(size_t i=0;i<n;++i){ unsigned v=(unsigned(b[1024+2*i])<<8)|b[1025+2*i]; w.pcm.push_back(static_cast<int16_t>(v>=32768?int(v)-65536:int(v))); } return w;
}
}
