#pragma once
#include "Codec.h"
namespace sy85 {
// Host state is an exact offline voice snapshot, never a MIDI command.
inline bool validSessionVoice(std::span<const uint8_t> b) noexcept {
 if(b.size()!=239)return false;
 try {auto f=decode(b);return f.size()==1 && f[0].kind=="VC" && f[0].checksum && f[0].count;}catch(...){return false;}
}
}
