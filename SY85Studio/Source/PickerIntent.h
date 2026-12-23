#pragma once
#include <optional>
#include <cstdint>
namespace sy85::ui {
// Keep the last selection only. A commit also waits out a recent full dump.
struct PickerChoice {int bank,slot;bool preview;};
struct PickerIntent {
 std::optional<PickerChoice> pending;
 uint64_t due=0;
 void cancel(){pending.reset();due=0;}
 void queue(int bank,int slot,bool preview,uint64_t now){pending=PickerChoice{bank,slot,preview};due=now+350;}
 std::optional<PickerChoice> take(uint64_t now){
  if(!pending||now<due)return {};
  auto p=pending;cancel();return p;
 }
};
}
