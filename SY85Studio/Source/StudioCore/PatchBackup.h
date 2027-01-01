#pragma once
#include "../BridgeState.h"
namespace sy85::studio {
// A project-scoped, read-only dependency source. No address is assumed
// to reflect hardware, and a new archive never merges unrelated sources.
struct PatchBackupSummary{size_t records=0,slots=0,ambiguous=0;};
inline std::optional<PatchBackupSummary> patchBackupSummary(std::span<const uint8_t> archive){
 auto index=sy85::multi::dependencies::index(archive);if(!index)return {};
 PatchBackupSummary result{index->count,index->records.size(),0};
 for(const auto& [slot,records]:index->records)if(records.size()>1)++result.ambiguous;
 return result;
}
inline bool mayReplacePatchBackup(std::span<const uint8_t> expected,std::span<const uint8_t> current,
 std::span<const uint8_t> replacement,bool sameEpoch,bool busy){
 return sameEpoch&&!busy&&std::equal(expected.begin(),expected.end(),current.begin(),current.end())&&
  sy85::decodeProjectState(current).has_value()&&sy85::multi::dependencies::validArchive(replacement);
}
}
