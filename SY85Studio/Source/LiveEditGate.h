#pragma once
namespace sy85 {
// Runtime-only: a connection alone (or a recalled patch) never authorises editing.
class LiveEditGate {
 bool synced=false;
public:
 constexpr void reset(){synced=false;}
 // Call only after explicit Send to Edit Buffer succeeds or the requested current
 // edit-buffer response validates. Transport success is not a hardware ACK.
 constexpr void synchronise(bool connected,bool loaded,bool native){
  synced=connected&&loaded&&!native;
 }
 constexpr bool active() const{return synced;}
};
}
