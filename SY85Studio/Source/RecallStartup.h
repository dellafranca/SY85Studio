#pragma once
#include <cstdint>
namespace sy85 {
// A restored project may precede host preparation and MIDI lease acquisition.
// Only the pre-selection phase can wait through host/transport transitions.
class RecallStartup {
 uint64_t quietUntil=0,stableSince=0;
 bool stable=false;
public:
 static constexpr uint64_t timeoutMs=45000, quarantineMs=2800, stableMs=750;
 void arm(uint64_t now){hostTransition(now);}
 void hostTransition(uint64_t now){quietUntil=now+quarantineMs;stable=false;stableSince=0;}
 bool ready(uint64_t now,bool prepared,bool connected){
  if(!prepared||!connected){stable=false;return false;}
  if(!stable){stable=true;stableSince=now;}
  return now>=quietUntil&&now>=stableSince&&now-stableSince>=stableMs;
 }
};
}
