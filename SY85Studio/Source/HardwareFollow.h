#pragma once
#include "ProgramSelect.h"
namespace sy85 {
// Require a fresh CC0 -> CC32 -> PC sequence on the configured channel.
// Never interpret a bare PC via bank state that may predate an offline recall.
struct HardwareSelection {std::optional<ProgramSelect> program;};
inline bool selectionByte(std::span<const uint8_t> b){
 return (b.size()==3&&(b[0]&0xf0)==0xb0&&(b[1]==0||b[1]==32))||
        (b.size()==2&&(b[0]&0xf0)==0xc0);
}
class HardwareFollow {
 uint8_t phase=0,msb=0,lsb=0,channel=0;
 uint64_t started=0,echoUntil=0;
 std::optional<ProgramSelect> echo;
public:
 void reset(){phase=0;channel=0;echo.reset();echoUntil=0;}
 void expectEcho(ProgramSelect p,uint64_t now){reset();echo=p;echoUntil=now+1500;}
 std::optional<HardwareSelection> input(std::span<const uint8_t> b,uint8_t ch,uint64_t now){
  if(!selectionByte(b)||ch<1||ch>16||(b[0]&15)+1!=ch)return {};
  if(channel!=ch||now<started||now-started>1000)phase=0;
  channel=ch;
  if(b.size()==3){
   if(b[2]>127){phase=0;return {};}
   if(b[1]==0){msb=b[2];started=now;phase=1;}
   else if(phase==1){lsb=b[2];phase=2;}
   else phase=0;
   return {};
  }
  bool complete=phase==2;phase=0;
  if(!complete)return {};
  std::optional<ProgramSelect> p;
  if(msb==0&&b[1]<64){
   bool perf=lsb>=64;int bank=lsb-(perf?64:0);
   if(bank%3==0&&bank/3<(perf?2:4)&&(perf||b[1]<63))
    p=ProgramSelect{perf,uint8_t(bank/3),b[1],ch};
  }
  bool own=p&&echo&&now<=echoUntil&&p->performance==echo->performance&&p->bank==echo->bank&&p->slot==echo->slot&&p->channel==echo->channel;
  echo.reset();
  if(own)return {};
  return HardwareSelection{p};
 }
};
// Old read replies have no transaction ID. Wait out any outstanding reply
// window, plus settle time; newer selections retain the quarantine deadline.
inline uint64_t followReadDue(uint64_t now,uint64_t priorDue,uint64_t voiceDeadline,uint64_t perfDeadline){
 return std::max({now+350,priorDue,voiceDeadline?voiceDeadline+100:0,perfDeadline?perfDeadline+100:0});
}
}
