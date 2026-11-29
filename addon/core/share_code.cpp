#include "core/share_code.hpp"

#include <cctype>
#include <miniz.h>

namespace rc {

std::optional<std::string> base64UrlDecode(std::string_view s) {
  auto val = [](char c) -> int {
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= 'a' && c <= 'z') return c - 'a' + 26;
    if (c >= '0' && c <= '9') return c - '0' + 52;
    if (c == '-') return 62;
    if (c == '_') return 63;
    return -1;
  };
  std::string out;
  uint32_t buf = 0;
  int bits = 0;
  for (char c : s) {
    int v = val(c);
    if (v < 0) return std::nullopt;
    buf = (buf << 6) | static_cast<uint32_t>(v);
    bits += 6;
    if (bits >= 8) {
      bits -= 8;
      out.push_back(static_cast<char>((buf >> bits) & 0xFF));
    }
  }
  return out;
}

Result<JsonText> shareCodeToJson(std::string_view code) {
  std::string clean;
  clean.reserve(code.size());
  for (char c : code)
    if (!std::isspace(static_cast<unsigned char>(c))) clean.push_back(c);
  if (clean.rfind(kSharePrefix, 0) != 0) return std::string("Share code must start with GW2RC1:");

  auto bytes = base64UrlDecode(std::string_view(clean).substr(kSharePrefix.size()));
  if (!bytes || bytes->empty()) return std::string("Share code is corrupted or incomplete.");

  // Raw deflate (no zlib header) into a bounded buffer: a rotation is a few KB, never more than kMaxJsonBytes.
  // miniz cannot tell "corrupt" from "does not fit", so both get one message.
  std::string json(kMaxJsonBytes, 0);
  const size_t n = tinfl_decompress_mem_to_mem(json.data(), json.size(), bytes->data(), bytes->size(), 0);
  if (n == TINFL_DECOMPRESS_MEM_TO_MEM_FAILED) return std::string("Share code is corrupted or too large.");
  json.resize(n);
  return JsonText{std::move(json)};
}

Result<Rotation> decodeShareCode(std::string_view code) {
  auto json = shareCodeToJson(code);
  if (auto* err = std::get_if<std::string>(&json)) return *err;
  return parseRotation(std::get<JsonText>(json).text);
}

}  // namespace rc
