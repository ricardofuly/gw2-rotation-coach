#include <doctest/doctest.h>
#include <windows.h>
#include "keys.hpp"

using namespace rc::plugin;

TEST_CASE("parses plain keys, function keys and punctuation") {
  CHECK(parseKey("1")->vk == '1');
  CHECK(parseKey("q")->vk == 'Q');
  CHECK(parseKey("F1")->vk == VK_F1);
  CHECK(parseKey("f12")->vk == VK_F12);
  CHECK(parseKey("`")->vk == VK_OEM_3);
  CHECK(parseKey("-")->vk == VK_OEM_MINUS);
  CHECK(parseKey("Space")->vk == VK_SPACE);
  CHECK(parseKey("NUM5")->vk == VK_NUMPAD5);
}

TEST_CASE("parses modifiers and mouse buttons") {
  auto k = parseKey("Shift+2");
  REQUIRE(k);
  CHECK(k->vk == '2');
  CHECK(k->shift);
  CHECK_FALSE(k->ctrl);
  auto c = parseKey("ctrl + alt + E");
  REQUIRE(c);
  CHECK(c->vk == 'E');
  CHECK(c->ctrl);
  CHECK(c->alt);
  CHECK(parseKey("M3")->vk == VK_MBUTTON);
  CHECK(parseKey("M4")->vk == VK_XBUTTON1);
  CHECK(parseKey("M5")->vk == VK_XBUTTON2);
}

TEST_CASE("rejects empty or unknown keys") {
  CHECK_FALSE(parseKey("").has_value());
  CHECK_FALSE(parseKey("Shift+").has_value());
  CHECK_FALSE(parseKey("Banana").has_value());
}

TEST_CASE("matches a pressed key to its slot with exact modifiers") {
  KeyMap m = buildKeyMap({{"weapon2", "2"}, {"heal", "Q"}, {"utility1", "Shift+2"}, {"elite", "V"}, {"swap", "`"}});
  CHECK(m.match(KeyChord{'2', false, false, false}) == "weapon2");
  CHECK(m.match(KeyChord{'2', true, false, false}) == "utility1");
  CHECK(m.match(KeyChord{'Q', false, false, false}) == "heal");
  CHECK(m.match(KeyChord{VK_OEM_3, false, false, false}) == "swap");
  CHECK(m.match(KeyChord{'Z', false, false, false}).empty());
  CHECK(m.match(KeyChord{'V', false, true, false}).empty());
}

TEST_CASE("chord from window messages") {
  CHECK(chordFromMessage(WM_KEYDOWN, 'Q', 0, false, false, false)->vk == 'Q');
  CHECK_FALSE(chordFromMessage(WM_KEYDOWN, 'Q', 1 << 30, false, false, false).has_value());  // auto-repeat
  CHECK_FALSE(chordFromMessage(WM_KEYUP, 'Q', 0, false, false, false).has_value());
  CHECK(chordFromMessage(WM_MBUTTONDOWN, 0, 0, false, false, false)->vk == VK_MBUTTON);
  CHECK(chordFromMessage(WM_XBUTTONDOWN, MAKEWPARAM(0, XBUTTON2), 0, false, false, false)->vk == VK_XBUTTON2);
  CHECK(chordFromMessage(WM_SYSKEYDOWN, VK_F1, 0, false, false, true)->alt);
}

TEST_CASE("a slot can have alternative keys separated by a slash") {
  KeyMap m = buildKeyMap({{"elite", "V / Ctrl+1"}});
  CHECK(m.match(KeyChord{'V', false, false, false}) == "elite");
  CHECK(m.match(KeyChord{'1', false, true, false}) == "elite");
  CHECK(primaryKey("V / Ctrl+1") == "V");
  CHECK(primaryKey("Q") == "Q");
}
