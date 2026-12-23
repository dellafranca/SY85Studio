#pragma once
#include "VoiceReadback.h"
#include "Performance.h"
#include "ProgramSelect.h"
#include "RecallStartup.h"
#include <optional>
namespace sy85 {
// One controlled transaction: device 1 edit buffers only. No saved bank/Song writes.
// Reconnect is strictly a read/compare operation, never a program select or bulk write.
class ProjectRecall {
public:
 enum class Phase {idle, waiting, settle, probe, beforeExit, exitBeforeRelease, beforeWrite, afterWrite, verify, finalExit, finalRelease};
 enum class Result {none, pending, verified, mismatch, failed};
private:
 Phase phase=Phase::idle;
 Result result_=Result::none;
 const char* reason_="";
 Phase failedAt=Phase::idle;
 pf::Bytes target;
 std::optional<ProgramSelect> selection;
 uint64_t due=0, expires=0;
 bool perf=false,restore=false,exitPressed=false;
 bool accepted(std::span<const uint8_t> b,uint64_t now)const{
  return now<=expires&&(perf?(pf::capture(b)&&pf::layout(b)):matchesVoiceReadback(b,expires,now));
 }
 void finish(Result r,const char* reason=""){failedAt=phase;phase=Phase::idle;result_=r;reason_=reason;}
public:
 static pf::Bytes normalise(std::span<const uint8_t> b,bool performance){
  try{
   if(performance&&pf::layout(b))return pf::editBuffer(b);
   if(!performance&&validSessionVoice(b))return editVoice(b,b[211]);
  }catch(...){}
  return {};
 }
 static const char* phaseName(Phase p){
  switch(p){
   case Phase::waiting:return "waiting for host and MIDI";
   case Phase::settle:return "program selected; settling";
   case Phase::probe:return "awaiting initial edit-buffer reply";
   case Phase::beforeExit:return "initial edit-buffer reply accepted";
   case Phase::exitBeforeRelease:return "initial EXIT pressed";
   case Phase::beforeWrite:return "initial EXIT released";
   case Phase::afterWrite:return "saved edit buffer queued";
   case Phase::verify:return "awaiting verification reply";
   case Phase::finalExit:return "verified edit buffer; settling";
   case Phase::finalRelease:return "final EXIT pressed";
   default:return "idle";
  }
 }
 Phase currentPhase()const{return phase;}
 const char* failureReason()const{return reason_;}
 const char* endedAt()const{return phaseName(failedAt);}
 bool active()const{return phase!=Phase::idle;}
 bool waiting()const{return phase==Phase::waiting;}
 bool restoring()const{return restore;}
 bool selecting()const{return phase==Phase::settle;}
 bool needsRelease()const{return exitPressed;}
 void released(){exitPressed=false;}
 bool performance()const{return perf;}
 Result result()const{return result_;}
 const pf::Bytes& expected()const{return target;}
 const auto& slot()const{return selection;}
 bool start(std::span<const uint8_t> b,bool performance,std::optional<ProgramSelect> p,bool write,uint64_t now){
  target=normalise(b,performance);selection=p;perf=performance;restore=write;exitPressed=false;reason_="";failedAt=Phase::idle;
  if(target.empty()||(write&&(!p||!p->valid()||p->performance!=perf))){finish(Result::failed,"invalid snapshot or slot");return false;}
  phase=Phase::waiting;result_=Result::pending;due=now+(write?2800:750);expires=now+(write?RecallStartup::timeoutMs:15000);return true;
 }
 void cancel(const char* why="cancelled"){if(active())finish(Result::failed,why);}
 void changed(const char* why="local or hardware state changed"){if(active())finish(Result::mismatch,why);}
 // Called only when the current transaction still owns the connection/state.
 // Timer delays leave ample DIN wire time and avoid reusing a previous response.
 template<class Send,class Select> void tick(uint64_t now,bool connected,Send send,Select select){
  if(!active())return;
  if(now>expires){finish(Result::failed,waiting()?"startup readiness timeout":"phase timeout");return;}
  if(!connected){if(!waiting())finish(Result::failed,"MIDI connection lost");return;}
  if(now<due)return;
  auto request=[&](Phase next){if(!send(perf?pf::request():requestVoice())){finish(Result::failed,"edit-buffer request queue rejected");return;}phase=next;expires=now+2500;};
  auto step=[&](const pf::Bytes& b,Phase next,uint64_t delay){if(!send(b)){finish(Result::failed,"SysEx queue rejected");return;}phase=next;due=now+delay;expires=due+2500;};
  switch(phase){
   case Phase::waiting:
    if(restore){if(!select(*selection)){finish(Result::failed,"program selection queue rejected");break;}phase=Phase::settle;due=now+600;expires=due+2500;}
    else request(Phase::verify);
    break;
   case Phase::settle:request(Phase::probe);break;
   case Phase::beforeExit:step(remoteExit(true),Phase::exitBeforeRelease,100);exitPressed=active();break;
   case Phase::exitBeforeRelease:step(remoteExit(false),Phase::beforeWrite,250);if(active())released();break;
   case Phase::beforeWrite:step(target,Phase::afterWrite,650);break;
   case Phase::afterWrite:request(Phase::verify);break;
   case Phase::finalExit:step(remoteExit(true),Phase::finalRelease,100);exitPressed=active();break;
   case Phase::finalRelease:if(send(remoteExit(false))){released();finish(Result::verified);}else finish(Result::failed,"final EXIT release queue rejected");break;
   default:break;
  }
 }
 void receive(std::span<const uint8_t> b,uint64_t now){
  if((phase!=Phase::probe&&phase!=Phase::verify)||!accepted(b,now))return;
  if(phase==Phase::probe){
   // Fresh mode/format proof before any bulk transmission.
   phase=Phase::beforeExit;due=now+400;expires=due+2500;
   return;
  }
  if(normalise(b,perf)!=target){finish(Result::mismatch,"edit-buffer readback differs from saved snapshot");return;}
  if(!restore){finish(Result::verified);return;}
  phase=Phase::finalExit;due=now+400;expires=due+2500;
 }
};
}
