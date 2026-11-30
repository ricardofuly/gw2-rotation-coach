#include <doctest/doctest.h>
#include "game_binds.hpp"

using namespace rc::plugin;

static const char* kXml = R"(<?xml version="1.0"?>
<InputBindings>
	<action name="Weapon Skill 1" id="18" device="Keyboard" button="49" device2="None"/>
	<action name="Weapon Skill 2" id="19" device="Keyboard" button="50" mod="0"/>
	<action name="Healing Skill" id="23" device="Keyboard" button="81"/>
	<action name="Utility Skill 1" id="24" device="Keyboard" button="69" mod="1"/>
	<action name="Utility Skill 2" id="25" device="Keyboard" button="82" mod="6"/>
	<action name="Elite Skill" id="27" device="Mouse" button="3"/>
	<action name="Profession Skill 5" id="79" device="Mouse" button="4"/>
	<action name="Utility Skill 3" id="26" device="None"/>
	<action name="Profession Skill 1" id="28" device="Keyboard" button="9999"/>
	<action name="Move Forward" id="0" device="Keyboard" button="87"/>
</InputBindings>)";

TEST_CASE("reads skill keys from the game's keybind XML") {
  auto b = parseGameBinds(kXml);
  CHECK(b.at("weapon1") == "1");
  CHECK(b.at("weapon2") == "2");
  CHECK(b.at("heal") == "Q");
  CHECK(b.at("utility1") == "Shift+E");
  CHECK(b.at("utility2") == "Ctrl+Alt+R");
  CHECK(b.at("elite") == "M4");
  CHECK(b.at("profession5") == "M5");
}

TEST_CASE("skips unbound actions, unknown key codes and non-skill actions") {
  auto b = parseGameBinds(kXml);
  CHECK(b.count("utility3") == 0);
  CHECK(b.count("profession1") == 0);
  CHECK(b.size() == 7);
}

TEST_CASE("bad or empty XML gives no binds") {
  CHECK(parseGameBinds("").empty());
  CHECK(parseGameBinds("<not xml").empty());
}

TEST_CASE("read labels are valid keys for the key map") {
  auto b = parseGameBinds(kXml);
  for (const auto& [slot, text] : b) CHECK_MESSAGE(parseKey(text).has_value(), text);
}

// Shape of a real export: only changed actions are listed; omitted attributes keep the default.
static const char* kUserXml = R"(<InputBindings>
    <action name="Trocar Armas" id="17" device2="Mouse" button2="4"/>
    <action name="Habilidade de Cura" id="23" device="Keyboard" button="81"/>
    <action name="Habilidade de Utilidade 3" id="26" device="Keyboard" button="67" device2="Keyboard" button2="50" mod2="2"/>
    <action name="Habilidade de Elite" id="27" device="Keyboard" button="86" device2="Keyboard" button2="49" mod2="2"/>
</InputBindings>)";

TEST_CASE("secondary keys are read as alternatives") {
  auto b = parseGameBinds(kUserXml, {{"swap", "`"}});
  CHECK(b.at("utility3") == "C / Ctrl+2");
  CHECK(b.at("elite") == "V / Ctrl+1");
  CHECK(b.at("heal") == "Q");
}

TEST_CASE("a missing primary bind keeps the default key") {
  auto b = parseGameBinds(kUserXml, {{"swap", "`"}});
  CHECK(b.at("swap") == "` / M5");
}

TEST_CASE("actions absent from the file are not returned (their default stands)") {
  auto b = parseGameBinds(kUserXml, {{"swap", "`"}});
  CHECK(b.count("weapon1") == 0);
  CHECK(b.count("profession1") == 0);
}
