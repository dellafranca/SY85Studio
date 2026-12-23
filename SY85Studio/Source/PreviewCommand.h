#pragma once
#include <cstdint>
#include <span>
#include <optional>
#include <vector>
namespace sy85 {
// Restricted, self-terminating audition command; not an arbitrary MIDI relay.
struct PreviewNote { int channel,key,velocity; };
inline bool validPreview(PreviewNote p){return p.channel>=1&&p.channel<=16&&p.key>=0&&p.key<=127&&p.velocity>=1&&p.velocity<=127;}
inline std::vector<uint8_t> previewPacket(PreviewNote p){
 if(!validPreview(p))return {};
 return {'S','Y','8','5','N',uint8_t(p.channel),uint8_t(p.key),uint8_t(p.velocity)};
}
inline std::optional<PreviewNote> parsePreviewPacket(std::span<const uint8_t> b){
 if(b.size()!=8||b[0]!='S'||b[1]!='Y'||b[2]!='8'||b[3]!='5'||b[4]!='N')return {};
 PreviewNote p{b[5],b[6],b[7]};if(!validPreview(p))return {};return p;
}
struct TimedPreview {
 std::optional<PreviewNote> note; uint64_t until=0;
 template<class Emit>void stop(Emit emit){if(note){emit(*note,false);note.reset();}until=0;}
 template<class Emit>void start(PreviewNote p,uint64_t now,Emit emit){if(!validPreview(p))return;stop(emit);emit(p,true);note=p;until=now+450;}
 template<class Emit>void tick(uint64_t now,Emit emit){if(note&&now>=until)stop(emit);}
};
}
