#pragma once
#include "core/rotation.hpp"

namespace rc {
constexpr std::string_view kSharePrefix = "GW2RC1:";
constexpr size_t kMaxJsonBytes = 256 * 1024;  // decoded rotation JSON limit
/// base64url (no padding) decode; nullopt on invalid characters.
std::optional<std::string> base64UrlDecode(std::string_view s);
struct JsonText { std::string text; };
/// Decodes a share code to its JSON text (not yet validated).
Result<JsonText> shareCodeToJson(std::string_view code);
}  // namespace rc
