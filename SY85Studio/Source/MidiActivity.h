#pragma once
#include <array>
#include <atomic>
#include <cstdint>
#include <span>
namespace sy85 {
// Passive note-on observation; no MIDI send or patch state dependencies.
constexpr uint32_t midiActivityBit(int channel)noexcept{
 return channel>=1&&channel<=16?uint32_t(1)<<(channel-1):0;
}
constexpr uint32_t noteOnActivity(std::span<const uint8_t> b)noexcept{
 return b.size()==3&&(b[0]&0xf0)==0x90&&b[1]<128&&b[2]>0&&b[2]<128
  ?midiActivityBit(int(b[0]&15)+1):0;
}
class MidiActivityMailbox {
 static_assert(std::atomic<uint32_t>::is_always_lock_free);
 std::atomic<uint32_t> pending{0};
public:
 void publish(uint32_t bits)noexcept{
  if(bits&0xffffu)pending.fetch_or(bits&0xffffu,std::memory_order_relaxed);
 }
 uint32_t take()noexcept{return pending.exchange(0,std::memory_order_relaxed);}
};
// Message-thread-only display state. A brief note remains visible even if
// it ended between UI timer ticks; repeated events extend just that lamp.
class MidiActivityHold {
 std::array<uint64_t,16> triggered{};
 uint32_t lit=0;
public:
 static constexpr uint64_t holdMs=200;
 uint32_t update(uint32_t received,uint64_t now)noexcept{
  for(int i=0;i<16;++i){
   const auto bit=midiActivityBit(i+1);
   if(received&bit){triggered[i]=now;lit|=bit;}
   else if((lit&bit)&&(now<triggered[i]||now-triggered[i]>=holdMs))lit&=~bit;
  }
  return lit;
 }
 void reset()noexcept{lit=0;triggered.fill(0);}
};
}
