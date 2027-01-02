#pragma once
#include <cstdint>
#include <span>
#include <optional>
#include <vector>
#include "ProgramSelect.h"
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
// A browser click is a one-shot audition intent, never a timer-driven
// consequence of a selection refresh, startup, recall, or hardware follow.
struct ProgramPreview {
 std::optional<ProgramSelect> target;
 uint64_t epoch=0,until=0;
 bool confirmed=false;
 static bool same(ProgramSelect a,ProgramSelect b){
  return a.performance==b.performance&&a.bank==b.bank&&a.slot==b.slot&&a.channel==b.channel;
 }
 void cancel(){target.reset();confirmed=false;epoch=until=0;}
 void begin(ProgramSelect p,uint64_t e,uint64_t now){
  cancel();if(p.valid()){target=p;epoch=e;until=now+5000;}
 }
 void verify(ProgramSelect p,uint64_t e,uint64_t now){
  if(!target)return;
  if(e!=epoch||now>=until||!same(*target,p)){cancel();return;}
  confirmed=true;
 }
 // Identity must still be the freshly verified selection when ready.
 // Busy transport can delay playback, but never replay after expiry.
 std::optional<ProgramSelect> take(uint64_t e,uint64_t now,bool current,bool ready){
  if(!target)return {};
  if(e!=epoch||now>=until||!current){cancel();return {};}
  if(!confirmed||!ready)return {};
  auto p=target;cancel();return p;
 }
};
struct TimedPreview {
 std::optional<PreviewNote> note; uint64_t until=0;
 template<class Emit>void stop(Emit emit){if(note){emit(*note,false);note.reset();}until=0;}
 template<class Emit>void start(PreviewNote p,uint64_t now,Emit emit){if(!validPreview(p))return;stop(emit);emit(p,true);note=p;until=now+450;}
 template<class Emit>void tick(uint64_t now,Emit emit){if(note&&now>=until)stop(emit);}
};
}
