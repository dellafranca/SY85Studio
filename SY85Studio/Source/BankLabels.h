#pragma once
#include <string_view>
namespace sy85::ui {
// Getting Started, pp. 21–22: each INTERNAL key selects two voice
// banks of 64. In Performance mode (p. 30), each key selects one bank.
// Presentation only: the zero-based wire bank indices never change.
inline constexpr const char* voiceBankLabel(int bank) noexcept{
 constexpr const char* labels[]{"Internal 1 I","Internal 1 II","Internal 2 I","Internal 2 II"};
 return bank>=0&&bank<4?labels[bank]:"Unmapped";
}
inline constexpr const char* compactVoiceBankLabel(int bank) noexcept{
 constexpr const char* labels[]{"INT 1 I","INT 1 II","INT 2 I","INT 2 II"};
 return bank>=0&&bank<4?labels[bank]:"Unmapped";
}
inline constexpr const char* performanceBankLabel(int bank) noexcept{
 return bank==0?"Performance 1":bank==1?"Performance 2":"Unmapped";
}
}
