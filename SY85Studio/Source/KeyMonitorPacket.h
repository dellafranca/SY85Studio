#pragma once
#include <array>
#include <cstdint>
#include <cstddef>
#include <span>
#include <optional>
namespace sy85 {
// Bridge-to-editor visual telemetry only; never accepted as a TX command.
// A full key snapshot prevents a dropped datagram from sticking a note.
struct KeyMonitorSnapshot{
 std::array<bool,128> keys{};
 uint32_t event=0;
};
inline std::array<uint8_t,25> keyMonitorPacket(const KeyMonitorSnapshot& s){
 std::array<uint8_t,25> b{'S','Y','8','5','K'};
 for(std::size_t n=0;n<128;++n)if(s.keys[n])b[5+n/8]|=uint8_t(1u<<(n%8));
 for(int j=0;j<4;++j)b[21+j]=uint8_t(s.event>>(j*8));
 return b;
}
inline std::optional<KeyMonitorSnapshot> parseKeyMonitorPacket(std::span<const uint8_t> b){
 if(b.size()!=25||b[0]!='S'||b[1]!='Y'||b[2]!='8'||b[3]!='5'||b[4]!='K')return {};
 KeyMonitorSnapshot s;
 for(std::size_t n=0;n<128;++n)s.keys[n]=(b[5+n/8]&(1u<<(n%8)))!=0;
 for(int j=0;j<4;++j)s.event|=uint32_t(b[21+j])<<(j*8);
 return s;
}
inline bool keyMonitorFresh(uint64_t stamp,uint64_t now){return stamp&&now>=stamp&&now-stamp<=350;}
}
