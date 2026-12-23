#pragma once
#include <optional>
#include <span>
#include <string>
#include <cstddef>
namespace sy85 {
struct PortIdentity {std::string id,name;};
// Prefer the exact saved endpoint. If enumeration renumbered it, the original
// full device name must be unique. Never pick a port by matching ID alone.
inline std::optional<std::size_t> savedPort(std::span<const PortIdentity> ports,const PortIdentity& saved){
 if(saved.id.empty()||saved.name.empty())return {};
 std::optional<std::size_t> exact,byName;
 std::size_t exactCount=0,nameCount=0;
 for(std::size_t i=0;i<ports.size();++i){
  if(ports[i].name!=saved.name)continue;
  byName=i;++nameCount;
  if(ports[i].id==saved.id){exact=i;++exactCount;}
 }
 if(exactCount)return exactCount==1?exact:std::nullopt;
 return nameCount==1?byName:std::nullopt;
}
}
