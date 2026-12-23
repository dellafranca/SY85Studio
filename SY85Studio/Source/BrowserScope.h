#pragma once
#include "FactoryDirectory.h"
#include <span>
#include <optional>
namespace sy85::patches {
inline constexpr bool inBrowserScope(const FactorySlot& s,bool performance,int bankFilter) noexcept {
 return s.performance==performance && (bankFilter==1 || (bankFilter>=2 && bankFilter<= (performance?3:5) && s.bank==bankFilter-2));
}
// Return the next eligible filtered row using the same path for buttons and
// keyboard. No wrap, no change when a boundary or all-drum filter is reached.
inline std::optional<int> adjacentBrowserRow(std::span<const size_t> rows,int selected,int delta,bool songScope){
 if(delta!=-1&&delta!=1)return {};
 int i=selected;
 if(i<0||i>=int(rows.size()))i=delta>0?-1:int(rows.size());
 for(i+=delta;i>=0&&i<int(rows.size());i+=delta){
  if(songScope||(rows[size_t(i)]<std::size(factory)&&!factory[rows[size_t(i)]].drum))return i;
 }
 return {};
}
}
