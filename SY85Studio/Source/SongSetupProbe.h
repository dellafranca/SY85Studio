#pragma once
#include "Codec.h"
#include <optional>
namespace sy85::songsetup {
// Yamaha MIDI Data Format lists 0065SS, address 0/0, as Seq Setup.
// READ ONLY: no setup parameter change or bulk transmission is permitted.
inline std::vector<uint8_t> request(uint8_t device=0){
 if(device>15)return {};
 auto b=requestVoice(device);b[12]='S';b[13]='S';b[28]=0;b[29]=0;return b;
}
inline bool valid(std::span<const uint8_t> b,uint8_t device=0)noexcept{
 if(device>15||b.size()<40||b.size()>1024||b[2]!=device||b[30]!=0||b[31]!=0)return false;
 try{auto f=decode(b);return f.size()==1&&f[0].kind=="SS"&&f[0].checksum&&f[0].count;}catch(...){return false;}
}
// Bulk table 5 (SEQ$SONG_NUM) suggests payload byte index 5. The
// v0.79 hardware captures of Songs 1 and 2 confirm this byte in a 68-byte SS frame.
// The general diagnostic candidate does not establish mode, authority, or playback state.
inline std::optional<int> candidate(std::span<const uint8_t> b,uint8_t device=0)noexcept{
 if(!valid(b,device)||b[37]>9)return {};
 return int(b[37]);
}
// Restrict navigation to the hardware-observed frame layout.
inline std::optional<int> selected(std::span<const uint8_t> b,uint8_t device=0)noexcept{
 if(b.size()!=68)return {};
 return candidate(b,device);
}
}
