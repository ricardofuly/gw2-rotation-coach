#pragma once
#include "core/rotation.hpp"

namespace rc {
constexpr std::string_view kSharePrefix = "GW2RC1:";
/// base64url (no padding) decode; nullopt on invalid characters.
std::optional<std::string> base64UrlDecode(std::string_view s);
}  // namespace rc
