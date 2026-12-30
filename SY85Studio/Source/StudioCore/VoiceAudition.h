#pragma once
#include "HierarchyView.h"
#include "../NativeVoice.h"
#include "../VoiceReadback.h"

namespace sy85::studio {
// A graph is never device authority. Only a normal, preserved Voice with
// the same preset reference as its graph waveform can be auditioned.
inline Bytes voiceAuditionCandidate(const HierarchyView& view){
 if(view.selection().focus!=Focus::sound)return {};
 auto b=view.branch();auto* s=view.node(b.sound);auto* w=view.node(b.waveform);
 if(!s||!w||s->kind()!=Kind::sound||w->kind()!=Kind::waveform||
    s->origin.profile!="SY85"||w->origin.profile!="SY85"||s->origin.unresolved)return {};
 const auto& raw=s->origin.native;
 if(!sy85::validSessionVoice(raw)||raw[2]>=16)return {};
 const auto ref=sy85::waves::reference(raw);
 if(!ref.preset()||(ref.bankFlags&~4)!=0||ref.number<1||ref.number>244||!std::get<Waveform>(w->asset).zones.empty())return {};
 if(w->origin.native!=Bytes{raw[sy85::waves::bankOffset],raw[sy85::waves::msOffset],raw[sy85::waves::lsOffset]})return {};
 return sy85::editVoice(raw,raw[211]);
}
// No program selection, bank writes, graph edits or local patch adoption.
// Every write is bounded by fresh matching device-1 edit-buffer readback.
// Interruption is fail-closed: never blindly restore over a changed synth.
class VoiceAudition {
public:
 enum class Phase {idle,capture,backup,exitPress,exitRelease,sendCandidate,readCandidate,verifyCandidate,
                   play,readBeforeRestore,verifyBeforeRestore,sendOriginal,readOriginal,verifyOriginal,complete};
 enum class Result {none,pending,restored,restoredNoNote,failed};
private:
 Phase phase_=Phase::idle,afterExit=Phase::idle;
 Result result_=Result::none;
 Bytes original_,candidate_;
 uint64_t due=0,deadline=0;
 bool sentCandidate_=false,exitHeld_=false,noteOk=false;
 const char* reason_="";
 void next(Phase p,uint64_t now,uint64_t delay=0){phase_=p;due=now+delay;deadline=due+2500;}
 void finish(Result r,const char* why){phase_=Phase::idle;result_=r;reason_=why;}
 void exitThen(Phase p,uint64_t now){afterExit=p;next(Phase::exitPress,now,400);}
 static Bytes normal(std::span<const uint8_t> b){
  return sy85::validSessionVoice(b)&&b[2]<16?sy85::editVoice(b,b[211]):Bytes{};
 }
public:
 bool active()const{return phase_!=Phase::idle;}
 Phase phase()const{return phase_;}
 Result result()const{return result_;}
 const char* reason()const{return reason_;}
 bool candidateSent()const{return sentCandidate_;}
 bool exitHeld()const{return exitHeld_;}
 const Bytes& original()const{return original_;}
 bool start(std::span<const uint8_t> original,std::span<const uint8_t> candidate,uint64_t now){
  if(active())return false;
  original_=normal(original);candidate_=normal(candidate);
  sentCandidate_=exitHeld_=noteOk=false;reason_="";
  if(original_.empty()||candidate_.empty()){finish(Result::failed,"Invalid Voice");return false;}
  result_=Result::pending;next(Phase::capture,now);return true;
 }
 void cancel(const char* why){if(active())finish(Result::failed,why);}
 template<class Send,class Backup,class Note>
 void tick(uint64_t now,bool queueEmpty,Send send,Backup backup,Note note){
  if(!active())return;
  if(now>deadline){cancel("Audition timed out; no further writes");return;}
  if(now<due||!queueEmpty)return;
  auto step=[&](const Bytes& frame,Phase p,uint64_t delay=0){
   if(!send(frame)){cancel("MIDI command rejected; no further writes");return false;}
   next(p,now,delay);return true;
  };
  switch(phase_){
   case Phase::capture:step(sy85::requestVoice(),Phase::backup);break;
   case Phase::backup:break; // waits for exact original readback
   case Phase::exitPress:if(step(sy85::remoteExit(true),Phase::exitRelease,100))exitHeld_=true;break;
   case Phase::exitRelease:if(step(sy85::remoteExit(false),afterExit,250))exitHeld_=false;break;
   case Phase::sendCandidate:
    if(!backup(original_)){cancel("Recovery backup failed; no Voice sent");break;}
    if(step(candidate_,Phase::readCandidate,650))sentCandidate_=true;
    break;
   case Phase::readCandidate:step(sy85::requestVoice(),Phase::verifyCandidate);break;
   case Phase::play:noteOk=note();next(Phase::readBeforeRestore,now,1100);break;
   case Phase::readBeforeRestore:step(sy85::requestVoice(),Phase::verifyBeforeRestore);break;
   case Phase::sendOriginal:step(original_,Phase::readOriginal,650);break;
   case Phase::readOriginal:step(sy85::requestVoice(),Phase::verifyOriginal);break;
   case Phase::complete:finish(noteOk?Result::restored:Result::restoredNoNote,
                              noteOk?"Audition complete; original Voice verified":"Original Voice verified; preview note not queued");break;
   default:break;
  }
 }
 void receive(std::span<const uint8_t> raw,uint64_t now){
  if(!active()||!sy85::matchesVoiceReadback(raw,deadline,now))return;
  auto b=normal(raw);
  switch(phase_){
   case Phase::backup:
    if(b!=original_){cancel("Current Voice differs from editor; receive it again");return;}
    exitThen(original_==candidate_?Phase::play:Phase::sendCandidate,now);break;
   case Phase::verifyCandidate:
    if(b!=candidate_){cancel("Candidate readback mismatch; do not restore blindly");return;}
    exitThen(Phase::play,now);break;
   case Phase::verifyBeforeRestore:
    if(b!=candidate_){cancel("Hardware Voice changed; restore cancelled");return;}
    exitThen(sentCandidate_?Phase::sendOriginal:Phase::complete,now);break;
   case Phase::verifyOriginal:
    if(b!=original_){cancel("Original Voice readback mismatch; use recovery backup");return;}
    exitThen(Phase::complete,now);break;
   // Even an unsolicited valid Voice during a settle window may signal
   // that the operator changed the synth. Do not overwrite it.
   case Phase::exitPress:case Phase::exitRelease:{
    const auto& expected=afterExit==Phase::sendCandidate||afterExit==Phase::complete?original_:candidate_;
    // For a same-Voice preview original and candidate are identical.
    if(b!=expected)cancel("Unexpected Voice during audition; no further writes");
    break;
   }
   case Phase::sendCandidate:case Phase::complete:
    if(b!=original_)cancel("Unexpected original Voice; no further writes");break;
   case Phase::play:case Phase::readBeforeRestore:case Phase::sendOriginal:
    if(b!=candidate_)cancel("Unexpected preview Voice; no further writes");break;
   default:break;
  }
 }
};
}
