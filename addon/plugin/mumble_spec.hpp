#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include "mumble/Mumble.h"

namespace rc::plugin {

struct SpecInfo {
  std::string profession;               // e.g. "Elementalist", as in rotation meta.profession
  std::optional<uint32_t> eliteSpec;    // empty for core builds
  bool operator==(const SpecInfo&) const = default;
};

std::optional<SpecInfo> readSpec(const Mumble::Identity* identity);
bool isEliteSpec(uint32_t specId);

}  // namespace rc::plugin
