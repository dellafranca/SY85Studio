#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>
#include <algorithm>
namespace sy85 {
// Owner's Manual Feature Reference p.214: direct-mode internal bank selection.
// One restricted atomic bridge datagram, not a general MIDI forwarding interface.
struct ProgramSelect {
 bool performance=false;
 uint8_t bank=0,slot=0,channel=1;
 bool valid()const{return bank<(performance?2:4)&&slot<64&&channel>=1&&channel<=16;}
};
inline std::vector<uint8_t> programPacket(ProgramSelect p){
 if(!p.valid())return {};
 return {'S','Y','8','5','P',uint8_t(p.performance),p.bank,p.slot,p.channel};
}
inline std::optional<ProgramSelect> parseProgramPacket(std::span<const uint8_t> b){
 if(b.size()!=9||b[0]!='S'||b[1]!='Y'||b[2]!='8'||b[3]!='5'||b[4]!='P'||b[5]>1)return {};
 ProgramSelect p{b[5]==1,b[6],b[7],b[8]};if(!p.valid())return {};return p;
}
inline std::vector<std::vector<uint8_t>> programMessages(ProgramSelect p){
 if(!p.valid())return {};
 auto cc=uint8_t(0xb0+p.channel-1),pc=uint8_t(0xc0+p.channel-1);
 return {{cc,0,0},{cc,32,uint8_t((p.performance?64:0)+3*p.bank)},{pc,p.slot}};
}
}
