#pragma once
#include <functional>
#include <optional>
#include <string>

namespace rc::plugin {
/// Blocking HTTP(S) GET; nullopt on any failure or non-200 status. Call from a worker thread.
using HttpGet = std::function<std::optional<std::string>(const std::string& url)>;
std::optional<std::string> winHttpGet(const std::string& url);
}  // namespace rc::plugin
