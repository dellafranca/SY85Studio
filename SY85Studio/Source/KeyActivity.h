#pragma once
#include <array>
#include <atomic>
#include <cstdint>
#include <cstddef>
#include <span>
namespace sy85 {
// One mailbox per input source avoids note-off from one source extinguishing another.
class KeyActivity {
 std::array<std::atomic<uint32_t>,128> held{};
 std::array<std::atomic<bool>,128> pulses{};
 std::atomic<uint32_t> latest{0};
public:
 void observe(std::span<const uint8_t> b) noexcept {
  if(b.size()!=3||b[1]>=128||b[2]>=128)return;
  const auto bit=uint32_t(1)<<(b[0]&15);
  switch(b[0]&0xf0){
   case 0x90: if(b[2]){held[b[1]].fetch_or(bit,std::memory_order_relaxed);pulses[b[1]].store(true,std::memory_order_relaxed);
     // 24-bit sequence, 7-bit note and one valid bit; display/learn only.
     auto old=latest.load(std::memory_order_relaxed);
     latest.store(((old+256u)&0xffffff00u)|128u|b[1],std::memory_order_relaxed);break;}
    [[fallthrough]];
   case 0x80:held[b[1]].fetch_and(~bit,std::memory_order_relaxed);break;
   case 0xb0:if(b[1]==120||b[1]==123)for(auto& x:held)x.fetch_and(~bit,std::memory_order_relaxed);break;
  }
 }
 std::array<bool,128> snapshot() noexcept{std::array<bool,128> a{};for(std::size_t i=0;i<a.size();++i)a[i]=(held[i].load(std::memory_order_relaxed)!=0)|pulses[i].exchange(false,std::memory_order_relaxed);return a;}
 uint32_t event()const noexcept{return latest.load(std::memory_order_relaxed);}
 void clear()noexcept{for(auto& x:held)x.store(0,std::memory_order_relaxed);for(auto& x:pulses)x.store(false,std::memory_order_relaxed);}
};
}
