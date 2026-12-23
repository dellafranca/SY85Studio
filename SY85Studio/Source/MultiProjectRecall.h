#pragma once
#include "Multi.h"
#include "SongNavigation.h"
#include "HardwareFollow.h"
#include "RecallStartup.h"
namespace sy85::multi {
// Processor-owned, bounded, one-shot project restore. The SY85 SS format
// has no playing/mode flag. STOP and SONG are documented panel commands;
// their receipt is not acknowledged. SS proves the numbered selection only.
// Never send MU/SS dumps, sequence/setup edits, Store or Run.
class ProjectRestore {
public:
 enum class Phase { idle,waiting,stopRelease,navigate,readMixer,awaitMixer,checkBeforeBatch,awaitBeforeBatch,writeBatch,verifyMixer,awaitVerify,checkAfter,awaitAfter };
 enum class Result { none,pending,verified,failed };
private:
 Phase phase=Phase::idle;
 Result result_=Result::none;
 const char* reason_="";
 Bytes saved_,target_,actual_;
 songsetup::Navigation nav;
 Live stream;
 std::array<std::array<int,8>,parts> sent{};
 uint64_t due=0,deadline=0,limit=0;
 bool stopHeld=false,writeStarted=false;
 static bool kind(std::span<const uint8_t> b,char a,char z){return b.size()>=16&&b[14]==a&&b[15]==z;}
 void finish(Result result,const char* why){phase=Phase::idle;result_=result;reason_=why;}
 void later(Phase next,uint64_t now,uint64_t delay=250){phase=next;due=now+delay;deadline=0;}
 void requested(Phase next,uint64_t now){phase=next;deadline=now+3000;}
 bool checking()const{return phase==Phase::awaitBeforeBatch||phase==Phase::awaitAfter;}
 bool sameHardware(std::span<const uint8_t> raw)const{return valid(raw)&&raw[2]==0&&sameSongName(raw,saved_);}
public:
 static const char* name(Phase p){
  switch(p){
   case Phase::waiting:return "waiting for host and MIDI";
   case Phase::stopRelease:return "STOP pressed";
   case Phase::navigate:return "selecting Song with SS readback";
   case Phase::readMixer:return "reading destination mixer";
   case Phase::awaitMixer:return "awaiting destination MU";
   case Phase::checkBeforeBatch:return "checking current Song before mixer changes";
   case Phase::awaitBeforeBatch:return "awaiting current Song proof";
   case Phase::writeBatch:return "applying supported mixer parameters";
   case Phase::verifyMixer:return "requesting final mixer readback";
   case Phase::awaitVerify:return "awaiting final MU";
   case Phase::checkAfter:return "checking final Song number";
   case Phase::awaitAfter:return "awaiting final SS";
   default:return "idle";
  }
 }
 bool active()const{return phase!=Phase::idle;}
 bool waiting()const{return phase==Phase::waiting;}
 Phase currentPhase()const{return phase;}
 Result result()const{return result_;}
 const char* reason()const{return reason_;}
 const Bytes& saved()const{return saved_;}
 const Bytes& actual()const{return actual_;}
 bool wrote()const{return writeStarted;}
 int song()const{return saved_.empty()?-1:saved_[31];}
 bool start(const Bytes& saved,uint64_t now){
  *this=ProjectRestore{};
  if(!valid(saved)||saved[2]!=0){finish(Result::failed,"invalid saved Multi or unsupported device");return false;}
  saved_=saved;
  for(auto& p:sent)p.fill(-1);
  phase=Phase::waiting;result_=Result::pending;limit=now+RecallStartup::timeoutMs;return true;
 }
 void cancel(const char* why){if(active())finish(Result::failed,why);}
 template<class Send>void release(bool sameEndpoint,Send send){
  if(stopHeld&&sameEndpoint)send(remoteStop(false));
  stopHeld=false;
  nav.cancel(sameEndpoint,[&](uint8_t key,bool pressed){return send(key==13?remoteSong(pressed):remoteSongStep(key==33,pressed));});
 }
 template<class Send>void tick(uint64_t now,bool connected,bool startupReady,bool drained,Send send){
  if(!active())return;
  auto fail=[&](const char* reason){finish(Result::failed,reason);};
  if(now>limit||(deadline&&now>deadline)){fail("Multi recall timed out");return;}
  if(!connected){if(!waiting())fail("MIDI lost after recall started");return;}
  if((waiting()&&!startupReady)||now<due||!drained)return;
  auto requestFrame=[&](const Bytes& b,Phase next){
   if(!send(b))fail("read request queue rejected");else requested(next,now);
  };
  switch(phase){
   case Phase::waiting:
    if(!send(remoteStop(true))){fail("STOP queue rejected");break;}
    stopHeld=true;limit=now+120000;later(Phase::stopRelease,now,100);break;
   case Phase::stopRelease:
    if(!send(remoteStop(false))){fail("STOP release queue rejected");break;}
    stopHeld=false;
    if(!nav.begin(song(),now+600)){fail("cannot start Song navigation");break;}
    later(Phase::navigate,now,600);break;
   case Phase::navigate:
    nav.tick(now,true,drained,[&](uint8_t key,bool pressed){
     return send(key==0?songsetup::request():key==13?remoteSong(pressed):remoteSongStep(key==33,pressed));
    });
    if(nav.result()==songsetup::Navigation::Result::failed)fail("Song navigation failed");
    else if(nav.result()==songsetup::Navigation::Result::selected)later(Phase::readMixer,now,400);
    break;
   case Phase::readMixer:requestFrame(request(song()),Phase::awaitMixer);break;
   case Phase::checkBeforeBatch:requestFrame(songsetup::request(),Phase::awaitBeforeBatch);break;
   case Phase::writeBatch:{
    // Use exactly the same field rules as the manually applied mixer.
    // Re-send level following a program change (the hardware can reset it).
    // The destination's unmapped bytes, routing, sequence and FX algorithms
    // are never written. Recheck the current Song before every small batch.
    stream.flush(target_,3,[&](const Bytes& b){
     auto m=parse(b);
     if(!m||!send(b))return false;
     writeStarted=true;sent[m->part][m->param]=m->value;
     if(m->param==1){
      auto level=wire(target_,m->part,2);
      if(!send(packet(m->part,2,level)))return false;
      sent[m->part][2]=level;
     }
     return true;
    },now);
    if(!stream.active())fail("mixer parameter queue rejected");
    else if(stream.settled(target_))later(Phase::verifyMixer,now,650);
    else later(Phase::checkBeforeBatch,now,150);
    break;
   }
   case Phase::verifyMixer:requestFrame(request(song()),Phase::awaitVerify);break;
   case Phase::checkAfter:requestFrame(songsetup::request(),Phase::awaitAfter);break;
   default:break;
  }
 }
 // A completed SS proof may share a receive batch with a later external
 // edit. Revoke it before the processor adopts the new hardware snapshot.
 void observeVerified(std::span<const uint8_t> b){
  if(result_!=Result::verified)return;
  bool conflict=selectionByte(b)||(b.size()==1&&(b[0]==0xfa||b[0]==0xfb));
  if(b.size()==11&&b[0]==0xf0&&b[1]==0x43&&b[3]==0x29&&b[4]<=2){
   auto m=parse(b);conflict=!m||wire(actual_,m->part,m->param)!=m->value;
  }
  if(kind(b,'S','S')){auto n=songsetup::selected(b);conflict=!n||*n!=song();}
  if(kind(b,'M','U')){conflict=!sameHardware(b)||!std::equal(b.begin(),b.end(),actual_.begin(),actual_.end());}
  if(conflict)finish(Result::failed,"external change after final Song proof");
 }
 // Reject external edits and starts throughout the transaction. Exact echoes
 // of previously sent values are tolerated, but never adopted as readback.
 void receive(std::span<const uint8_t> raw,uint64_t now){
  if(!active()||waiting())return;
  if(raw.size()==1&&(raw[0]==0xfa||raw[0]==0xfb)){cancel("hardware transport started");return;}
  if(selectionByte(raw)){cancel("external program selection");return;}
  if(raw.size()==11&&raw[0]==0xf0&&raw[1]==0x43&&raw[3]==0x29&&raw[4]<=2){
   auto m=parse(raw);
   if(!m||sent[m->part][m->param]!=m->value){cancel("external or unexpected parameter edit");}
   return;
  }
  if(phase==Phase::navigate){nav.receive(raw,now);return;}
  if(kind(raw,'S','S')){
   auto n=songsetup::selected(raw);
   if(!n||*n!=song()){cancel("current Song readback invalid or changed");return;}
   if(!checking())return;
   if(now>deadline){cancel("late Song readback");return;}
   if(phase==Phase::awaitAfter){finish(Result::verified,"Song and supported mixer readback matched");return;}
   later(Phase::writeBatch,now,100);return;
  }
  if(!kind(raw,'M','U'))return;
  if(phase!=Phase::awaitMixer&&phase!=Phase::awaitVerify)return;
  if(now>deadline||!sameHardware(raw)){cancel("invalid MU or saved Song name differs");return;}
  if(phase==Phase::awaitMixer){
   target_=mergeMixer(raw,saved_);
   if(target_.empty()||!stream.arm(raw)){cancel("unsupported mixer assignment");return;}
   // Build even on an unchanged Song; never write if all supported wire
   // fields already match. Verify freshly selected Song again either way.
   if(stream.settled(target_)){actual_=Bytes(raw.begin(),raw.end());later(Phase::checkAfter,now);}
   else later(Phase::checkBeforeBatch,now);
   return;
  }
  auto difference=differences(target_,raw);
  if(!difference||!difference->empty()){cancel("final mixer readback differs");return;}
  for(int p=0;p<parts;++p){
   if((wire(target_,p,0)&240)!=(wire(raw,p,0)&240)||(wire(target_,p,6)&15)!=(wire(raw,p,6)&15)){
    cancel("hardware output or FX stage routing changed");return;
   }
  }
  actual_=Bytes(raw.begin(),raw.end());later(Phase::checkAfter,now);
 }
};
}
