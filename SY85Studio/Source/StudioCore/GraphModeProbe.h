#pragma once
#include "../Multi.h"
#include "../VoiceReadback.h"
#include "../PerformanceLive.h"
#include "../SongSetupProbe.h"

namespace sy85::studio {
// Hardware acceptance only: no program change, parameter edit, bulk write,
// store, or sequence operation. Freeze the Song graph while testing its
// physical mode excursion. SS and MU match before and after; VC/PF reply
// is evidence of a readable buffer, not proof of the actual panel mode.
class GraphModeProbe {
public:
 enum class Phase {idle,preSetup,preSetupReply,preMixer,preMixerReply,modePress,modeRelease,
                   patchRead,patchReply,hold,songPress,songRelease,postSetup,postSetupReply,
                   postMixer,postMixerReply,done,failed};
private:
 Phase phase_=Phase::idle;
 bool performance_=false,switched_=false;
 int held_=0;
 uint64_t due=0,deadline=0;
 sy85::multi::Bytes mixer_,buffer_;
 const char* reason_="";
 void next(Phase p,uint64_t now,uint64_t delay=0){phase_=p;due=now+delay;deadline=due+3000;}
public:
 bool active()const{return phase_!=Phase::idle&&phase_!=Phase::done&&phase_!=Phase::failed;}
 bool verified()const{return phase_==Phase::done;}
 bool switched()const{return switched_;}
 bool performance()const{return performance_;}
 Phase phase()const{return phase_;}
 int held()const{return held_;}
 const char* reason()const{return reason_;}
 const auto& buffer()const{return buffer_;}
 bool begin(bool performance,std::span<const uint8_t> mixer,uint64_t now){
  if(active()||!sy85::multi::valid(mixer)||mixer[2]!=0)return false;
  performance_=performance;switched_=false;held_=0;buffer_.clear();
  mixer_.assign(mixer.begin(),mixer.end());reason_="";next(Phase::preSetup,now);return true;
 }
 void fail(const char* reason){if(active()){phase_=Phase::failed;reason_=reason;}}
 template<class Send> void tick(uint64_t now,bool current,bool drained,Send send){
  if(!active())return;
  if(!current){fail("MIDI connection or local Song changed");return;}
  if(now>deadline){fail("Mode session read or MIDI queue timed out");return;}
  if(now<due||!drained)return;
  auto step=[&](const auto& frame,Phase p,uint64_t delay=0){
   if(!send(frame)){fail("MIDI command rejected");return false;}
   next(p,now,delay);return true;
  };
  switch(phase_){
   case Phase::preSetup:step(sy85::songsetup::request(),Phase::preSetupReply);break;
   case Phase::preMixer:step(sy85::multi::request(mixer_[31]),Phase::preMixerReply);break;
   case Phase::modePress:
    if(step(sy85::remotePatchMode(performance_,true),Phase::modeRelease,100)){
     held_=performance_?11:12;switched_=true;
    }break;
   case Phase::modeRelease:
    if(step(sy85::remotePatchMode(performance_,false),Phase::patchRead,500))held_=0;break;
   case Phase::patchRead:
    step(performance_?sy85::pf::request():sy85::requestVoice(),Phase::patchReply);break;
   case Phase::hold:next(Phase::songPress,now);break;
   case Phase::songPress:
    if(step(sy85::remoteSong(true),Phase::songRelease,100))held_=13;break;
   case Phase::songRelease:
    if(step(sy85::remoteSong(false),Phase::postSetup,500))held_=0;break;
   case Phase::postSetup:step(sy85::songsetup::request(),Phase::postSetupReply);break;
   case Phase::postMixer:step(sy85::multi::request(mixer_[31]),Phase::postMixerReply);break;
   default:break;
  }
 }
 bool receive(std::span<const uint8_t> raw,uint64_t now){
  if(!active()||raw.size()<16||now>deadline)return false;
  const auto kind=[&](char a,char b){return raw[14]==a&&raw[15]==b;};
  if((phase_==Phase::preSetupReply||phase_==Phase::postSetupReply)&&kind('S','S')){
   auto song=sy85::songsetup::selected(raw);
   if(!song||*song!=mixer_[31])fail("Selected Song does not match the Arrangement");
   else next(phase_==Phase::preSetupReply?Phase::preMixer:Phase::postMixer,now,200);
   return true;
  }
  if((phase_==Phase::preMixerReply||phase_==Phase::postMixerReply)&&kind('M','U')){
   if(!sy85::multi::matches(raw,mixer_[31],deadline,now)||!std::ranges::equal(raw,mixer_))
    fail("Song mixer differs from original; no restoration write attempted");
   else if(phase_==Phase::preMixerReply)next(Phase::modePress,now,200);
   else {phase_=Phase::done;reason_="Original Song number and mixer verified";}
   return true;
  }
  if(phase_==Phase::patchReply&&kind(performance_?'P':'V',performance_?'F':'C')){
   const bool valid=performance_?(sy85::pf::capture(raw)&&sy85::pf::layout(raw)):
                                  sy85::matchesVoiceReadback(raw,deadline,now);
   if(!valid){fail("Unsupported or unexpected edit-buffer reply");return true;}
   buffer_.assign(raw.begin(),raw.end());
   // Give the operator time to observe the actual LCD mode. No parameter
   // or patch data is sent. Return to the original Song, never select another.
   next(Phase::hold,now,5000);return true;
  }
  return false;
 }
};
}
