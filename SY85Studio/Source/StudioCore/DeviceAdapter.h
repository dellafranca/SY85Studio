#pragma once
#include "AssetGraph.h"
#include <span>
#include <string_view>

namespace sy85::studio {
// The first device boundary is intentionally offline-only. No write, transport,
// port, timer or hardware authority exists in this interface. Future adapters
// must establish their own format and capability evidence.
class DeviceAdapter {
public:
 virtual ~DeviceAdapter()=default;
 virtual std::string_view profile()const noexcept=0;
 virtual std::optional<Project> importLegacyState(std::span<const uint8_t> bytes)const=0;
};
}
