#pragma once
#include <string>
#include <string_view>
#include <vector>

namespace rc::plugin {
void setLanguage(std::string_view lang);       // "en" | "pt-BR"
const char* tr(std::string_view key);          // unknown key → the key itself
std::vector<std::string> i18nKeys(std::string_view lang);  // sorted
}  // namespace rc::plugin
