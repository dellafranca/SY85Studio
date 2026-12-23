#pragma once
#include "SessionVoice.h"
namespace sy85 {
// A normal Voice edit-buffer response has no program address or transaction ID.
// Only accept it as a sync response during the outstanding device-1 request.
// Do not infer any hardware authority from a local snapshot or factory label.
inline bool matchesVoiceReadback(std::span<const uint8_t> raw,uint64_t deadline,uint64_t now) noexcept {
 return deadline!=0&&now<=deadline&&validSessionVoice(raw)
     &&raw[2]==0&&raw[30]==127&&raw[31]==0;
}
}
