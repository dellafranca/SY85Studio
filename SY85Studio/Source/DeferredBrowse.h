#pragma once
#include "ProgramSelect.h"
namespace sy85 {
// A new Performance cannot discard queued temporary volume restoration.
// Wait for the queue to drain and reserve a short DIN/bridge settling gap.
// Queue acceptance is NOT hardware acknowledgement.
class DeferredBrowse {
 std::optional<ProgramSelect> target;
 uint64_t epoch=0,expires=0,settles=0;
public:
 enum class Result{idle,waiting,ready,cancelled};
 bool active()const{return target.has_value();}
 void cancel(){target.reset();settles=expires=0;}
 bool start(ProgramSelect p,uint64_t e,uint64_t now){
  if(active()||!p.valid()||!p.performance)return false;
  target=p;epoch=e;expires=now+2000;settles=0;return true;
 }
 Result poll(uint64_t e,uint64_t now,bool authority,bool drained){
  if(!active())return Result::idle;
  if(e!=epoch||!authority||now>=expires){cancel();return Result::cancelled;}
  if(!drained){settles=0;return Result::waiting;}
  if(!settles)settles=now+150;
  return now>=settles?Result::ready:Result::waiting;
 }
 std::optional<ProgramSelect> take(){auto p=target;cancel();return p;}
};
}
