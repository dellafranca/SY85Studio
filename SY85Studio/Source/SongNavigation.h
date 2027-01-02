#pragma once
#include "SongSetupProbe.h"
#include <algorithm>
namespace sy85::songsetup {
// One explicit browser action. Only SONG/INC/DEC remote key pairs and
// read-only SS requests. No guessed setup parameter writes, retries, wrap
// around, or authority to edit. All times are message-thread milliseconds.
class Navigation {
 enum class Phase { idle,modePress,modeRelease,readDue,readWait,stepPress,stepRelease,done,failed };
 Phase phase=Phase::idle;
 int target=-1,expected=-1,steps=0,direction=0;
 uint64_t due=0,deadline=0,limit=0;
 uint8_t held=0;
public:
 enum class Result { none,selected,failed };
 bool active()const{return phase!=Phase::idle&&phase!=Phase::done&&phase!=Phase::failed;}
 bool waiting()const{return phase==Phase::readWait;}
 Result result()const{return phase==Phase::done?Result::selected:phase==Phase::failed?Result::failed:Result::none;}
 int destination()const{return target;}
 int moves()const{return steps;}
 uint64_t quarantine(uint64_t now)const{return std::max(now+400,deadline?deadline+100:0);}
 bool begin(int song,uint64_t now,int verifiedCurrent=-1){
  if(phase!=Phase::idle||song< -1||song>9)return false;
  target=song;expected=verifiedCurrent;steps=0;direction=0;due=now;deadline=0;limit=now+45000;held=0;phase=verifiedCurrent>=0&&verifiedCurrent<=9?Phase::readDue:Phase::modePress;return true;
 }
 template<class Send> void cancel(bool sameEndpoint,Send send){
  auto key=held;*this=Navigation{};
  if(key&&sameEndpoint)send(key,false);
 }
 template<class Send> void tick(uint64_t now,bool current,bool drained,Send send){
  if(!active())return;
  auto fail=[&]{phase=Phase::failed;if(held&&current&&send(held,false))held=0;};
  if(!current||now>limit||(waiting()&&now>deadline)){fail();return;}
  if(waiting()||now<due||!drained)return;
  switch(phase){
   case Phase::modePress:case Phase::stepPress:{
    uint8_t key=phase==Phase::modePress?13:direction>0?33:32;
    if(!send(key,true)){fail();return;}
    held=key;due=now+100;
    if(phase==Phase::modePress)phase=Phase::modeRelease;else{++steps;phase=Phase::stepRelease;}
    return;
   }
   case Phase::modeRelease:case Phase::stepRelease:
    if(!send(held,false)){phase=Phase::failed;return;}
    held=0;phase=Phase::readDue;due=now+400;return;
   case Phase::readDue:
    if(!send(0,false)){fail();return;} // 0 means the exact SS request
    deadline=now+3000;phase=Phase::readWait;return;
   default:return;
  }
 }
 // True only for consumed SS responses in the outstanding request window.
 // A checksum-valid but wrong-sized/invalid numbered response fails closed.
 bool receive(std::span<const uint8_t> raw,uint64_t now){
  if(!waiting()||raw.size()<16||raw[14]!='S'||raw[15]!='S')return false;
  if(now>deadline){phase=Phase::failed;return true;}
  auto n=selected(raw);
  if(!n||(expected>=0&&*n!=expected)){phase=Phase::failed;return true;}
  deadline=0;
  if(target==-1)target=*n;
  if(*n==target){phase=Phase::done;return true;}
  if(steps>=9){phase=Phase::failed;return true;}
  direction=target>*n?1:-1;expected=*n+direction;phase=Phase::stepPress;due=now+300;return true;
 }
};
}
