#pragma once
#include <cstdint>
#include <vector>
#include <stdexcept>
#include <cstddef>
namespace sy85::sds {
using Bytes=std::vector<uint8_t>;
// Universal non-realtime MIDI SDS; no Yamaha-specific addressing assumptions.
inline Bytes request(unsigned device,unsigned sample){if(device>127||sample>16383)throw std::invalid_argument("SDS address");return {0xf0,0x7e,uint8_t(device),3,uint8_t(sample&127),uint8_t(sample>>7),0xf7};}
inline void validate(const Bytes& b,size_t n,unsigned command){if(b.size()!=n||b.front()!=0xf0||b.back()!=0xf7||b[1]!=0x7e||b[3]!=command)throw std::invalid_argument("SDS framing");for(size_t i=1;i+1<b.size();++i)if(b[i]>127)throw std::invalid_argument("SDS data byte");}
inline unsigned u21(const Bytes& b,size_t i){return unsigned(b[i])|(unsigned(b[i+1])<<7)|(unsigned(b[i+2])<<14);}
struct Header {unsigned device,sample,bits,period,length,loopStart,loopEnd,loopType;};
inline Header header(const Bytes& b){validate(b,21,1);Header h{b[2],unsigned(b[4])|(unsigned(b[5])<<7),b[6],u21(b,7),u21(b,10),u21(b,13),u21(b,16),b[19]};if(h.bits<8||h.bits>28||!h.period)throw std::invalid_argument("SDS sample format");return h;}
inline Bytes packet(const Bytes& b,unsigned device,unsigned sequence){validate(b,127,2);if(device>127||sequence>127||b[2]!=device||b[4]!=sequence)throw std::invalid_argument("SDS sequence/device");uint8_t x=0;for(size_t i=1;i<125;++i)x^=b[i];if(x!=b[125])throw std::invalid_argument("SDS checksum");return Bytes(b.begin()+5,b.begin()+125);}
// SDS sample words are offset binary, MSB first, left justified in 7-bit groups.
inline int16_t decode16(uint8_t a,uint8_t b,uint8_t c){if(a>127||b>127||c>127||(c&31))throw std::invalid_argument("SDS 16-bit word");return int16_t(int((unsigned(a)<<9)|(unsigned(b)<<2)|(unsigned(c)>>5))-32768);}
}
