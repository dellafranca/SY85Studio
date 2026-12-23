#pragma once
#include "HardwareFollow.h"
namespace sy85 {
enum class MidiRouting { host, direct, hybrid };
constexpr MidiRouting defaultRouting(bool standalone){return standalone?MidiRouting::host:MidiRouting::hybrid;}
constexpr MidiRouting restoredVstRouting(bool bridge,bool emptyLegacyState){
 return bridge||emptyLegacyState?MidiRouting::hybrid:MidiRouting::host;
}
constexpr bool directPorts(MidiRouting m) { return m != MidiRouting::host; }
constexpr bool allowPhysicalPorts(MidiRouting m, bool standalone) { return standalone && directPorts(m); }
constexpr bool hostNotes(MidiRouting m) { return m != MidiRouting::direct; }
// Channel voice messages pass unchanged in Multi; do not consume bank/program
// messages for a single-voice follow channel. The DAW owns track-to-channel
// assignment. SysEx is always handled by the separately allowlisted path.
inline bool passHostMessage(MidiRouting mode,bool managed,bool multi,bool follow,int followChannel,std::span<const uint8_t> bytes){
 if(!hostNotes(mode)||bytes.empty()||bytes[0]==0xf0)return false;
 if(managed&&!multi&&follow&&selectionByte(bytes)&&int(bytes[0]&15)+1==followChannel)return false;
 return true;
}
}
