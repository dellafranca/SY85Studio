#pragma once
#include "WaveformCatalog.h"
#include <cmath>
namespace sy85 {
// Experimental audition mapping, NOT Yamaha's measured cutoff law.
// Raw waveform identity: preserve the two MIDI bytes without assuming their encoding
// or equating the voice waveform number with an SDS sample address.
struct WaveReference { uint8_t bank=0, first=0, second=0; bool operator==(const WaveReference&) const = default; };
struct NativeVoice { int cutoff=127, level=127; WaveReference wave{}; };
inline NativeVoice nativeVoice(std::span<const uint8_t> b) {
 auto f=decode(b); if(b.size()!=239||f.size()!=1||f[0].kind!="VC"||!f[0].checksum||!f[0].count) throw std::invalid_argument("Invalid normal voice");
 return {b[211],b[148],{b[waves::bankOffset],b[waves::msOffset],b[waves::lsOffset]}};
}
// A manual association is not a decoded Yamaha waveform-to-SDS mapping.
inline bool matchesManualAssociation(const WaveReference& expected, std::span<const uint8_t> voice){return nativeVoice(voice).wave==expected;}
inline double nativeCutoff(int raw,double rate){return std::min(rate*.45,20.*std::pow(1000.,std::clamp(raw,0,127)/127.));}
}
