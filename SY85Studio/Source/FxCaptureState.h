#pragma once
namespace sy85::fx {
// A report must come from a completed explicit receive, not the old snapshot
// left on screen during or after a MIDI transfer.
struct CaptureState {
 bool pending=false,ready=false,failed=false;
 void mark(){pending=ready=failed=false;}
 void begin(){pending=true;ready=failed=false;}
 void finish(bool ok){if(pending){pending=false;ready=ok;failed=!ok;}}
 void changed(){ready=false;}
 void invalidate(){pending=ready=false;failed=true;}
 bool canCopy(bool busy)const{return ready&&!pending&&!busy;}
};
}
