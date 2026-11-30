#include "keys.hpp"

#include <windows.h>

#include <algorithm>
#include <cctype>

namespace rc::plugin {
namespace {

std::string upperTrim(std::string_view s) {
  std::string out;
  for (char c : s)
    if (!std::isspace(static_cast<unsigned char>(c))) out.push_back(static_cast<char>(std::toupper(static_cast<unsigned char>(c))));
  return out;
}

std::optional<uint32_t> vkFor(const std::string& k) {
  if (k.size() == 1) {
    const char c = k[0];
    if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) return static_cast<uint32_t>(c);
    switch (c) {
      case '`': case '~': return VK_OEM_3;
      case '-': return VK_OEM_MINUS;
      case '=': return VK_OEM_PLUS;
      case '[': return VK_OEM_4;
      case ']': return VK_OEM_6;
      case '\\': return VK_OEM_5;
      case ';': return VK_OEM_1;
      case '\'': return VK_OEM_7;
      case ',': return VK_OEM_COMMA;
      case '.': return VK_OEM_PERIOD;
      case '/': return VK_OEM_2;
      default: return std::nullopt;
    }
  }
  if (k.size() >= 2 && k[0] == 'F' && std::all_of(k.begin() + 1, k.end(), ::isdigit)) {
    int n = std::stoi(k.substr(1));
    if (n >= 1 && n <= 24) return static_cast<uint32_t>(VK_F1 + n - 1);
  }
  if (k.size() == 4 && k.rfind("NUM", 0) == 0 && std::isdigit(static_cast<unsigned char>(k[3])))
    return static_cast<uint32_t>(VK_NUMPAD0 + (k[3] - '0'));
  if (k == "M3" || k == "MOUSE3") return VK_MBUTTON;
  if (k == "M4" || k == "MOUSE4") return VK_XBUTTON1;
  if (k == "M5" || k == "MOUSE5") return VK_XBUTTON2;
  if (k == "SPACE") return VK_SPACE;
  if (k == "TAB") return VK_TAB;
  return std::nullopt;
}

}  // namespace

std::optional<KeyChord> parseKey(std::string_view text) {
  std::string s = upperTrim(text);
  if (s.empty()) return std::nullopt;
  KeyChord chord;
  for (;;) {
    auto plus = s.find('+');
    if (plus == std::string::npos || plus == 0) break;  // "+" alone stays a key name
    std::string mod = s.substr(0, plus);
    if (mod == "SHIFT") chord.shift = true;
    else if (mod == "CTRL" || mod == "CONTROL") chord.ctrl = true;
    else if (mod == "ALT") chord.alt = true;
    else return std::nullopt;
    s = s.substr(plus + 1);
  }
  auto vk = vkFor(s);
  if (!vk) return std::nullopt;
  chord.vk = *vk;
  return chord;
}

std::optional<KeyChord> chordFromMessage(unsigned msg, uint64_t wParam, int64_t lParam, bool shift, bool ctrl, bool alt) {
  uint32_t vk = 0;
  switch (msg) {
    case WM_KEYDOWN:
    case WM_SYSKEYDOWN:
      if (lParam & (1LL << 30)) return std::nullopt;  // auto-repeat while held
      vk = static_cast<uint32_t>(wParam);
      break;
    case WM_MBUTTONDOWN: vk = VK_MBUTTON; break;
    case WM_XBUTTONDOWN: vk = GET_XBUTTON_WPARAM(static_cast<WPARAM>(wParam)) == XBUTTON2 ? VK_XBUTTON2 : VK_XBUTTON1; break;
    default: return std::nullopt;
  }
  if (vk == VK_SHIFT || vk == VK_CONTROL || vk == VK_MENU) return std::nullopt;
  return KeyChord{vk, shift, ctrl, alt};
}

std::string KeyMap::match(const KeyChord& pressed) const {
  for (const auto& [chord, slot] : entries)
    if (chord == pressed) return slot;
  return {};
}

std::string primaryKey(std::string_view text) {
  const auto slash = text.find(" / ");
  std::string_view first = slash == std::string_view::npos ? text : text.substr(0, slash);
  while (!first.empty() && first.back() == ' ') first.remove_suffix(1);
  while (!first.empty() && first.front() == ' ') first.remove_prefix(1);
  return std::string(first);
}

KeyMap buildKeyMap(const std::map<std::string, std::string>& slotKeys) {
  KeyMap m;
  for (const auto& [slot, text] : slotKeys) {
    std::string_view rest = text;
    for (;;) {
      const auto slash = rest.find(" / ");
      if (auto k = parseKey(rest.substr(0, slash))) m.entries.emplace_back(*k, slot);
      if (slash == std::string_view::npos) break;
      rest = rest.substr(slash + 3);
    }
  }
  return m;
}

}  // namespace rc::plugin
