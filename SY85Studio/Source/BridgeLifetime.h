#pragma once
#include <cstdint>
namespace sy85 {
inline constexpr bool bridgeIdleExpired(uint64_t openedAt,uint64_t lastHello,uint64_t now){
 const auto last=lastHello?lastHello:openedAt;
 return last&&now>=last&&now-last>=15000;
}
}
