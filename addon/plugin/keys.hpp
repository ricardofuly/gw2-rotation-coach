#pragma once
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace rc::plugin {

struct KeyChord {
  uint32_t vk = 0;  // Windows virtual-key code (mouse buttons: VK_MBUTTON, VK_XBUTTON1/2)
  bool shift = false, ctrl = false, alt = false;
  bool operator==(const KeyChord&) const = default;
};

/// "Q", "1", "F1", "Shift+2", "Ctrl+Alt+E", "`", "Space", "NUM5", "M3"/"M4"/"M5" (mouse). Case-insensitive.
std::optional<KeyChord> parseKey(std::string_view text);

/// Key press from a window message; nullopt for anything but a fresh key/mouse-button press.
std::optional<KeyChord> chordFromMessage(unsigned msg, uint64_t wParam, int64_t lParam, bool shift, bool ctrl, bool alt);

class KeyMap {
 public:
  std::string match(const KeyChord& pressed) const;  // slot name or empty
  std::vector<std::pair<KeyChord, std::string>> entries;
};

/// First alternative of "A / B" (what is shown under the icon).
std::string primaryKey(std::string_view text);

/// slot → key text (the same text shown under the icons); "A / B" binds both keys.
KeyMap buildKeyMap(const std::map<std::string, std::string>& slotKeys);

}  // namespace rc::plugin
