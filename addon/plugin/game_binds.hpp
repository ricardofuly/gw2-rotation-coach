#pragma once
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include "keys.hpp"

namespace rc::plugin {

/// Skill slot → key text ("Q", "Shift+E", "M4") from the game's keybind XML
/// (<InputBindings><action id=".." device="Keyboard|Mouse|None" button=".." mod=".."/>), the format GW2 exports
/// to Documents/Guild Wars 2/InputBinds and Nexus keeps in addons/Nexus/GameBinds.xml.
/// Action ids are EGameBinds from Nexus.h; mod bits: Shift 1, Ctrl 2, Alt 4. Primary and secondary binds are
/// joined as "A / B". The game only exports changed actions and omits unchanged attributes: an action that is not
/// listed is not returned (its default stands), and a missing primary bind takes defaults[slot].
/// Keys whose game code is not known here are left out (the manual setting stays for those slots).
std::map<std::string, std::string> parseGameBinds(std::string_view xml,
                                                  const std::map<std::string, std::string>& defaults = {});

/// Nexus's file if present, else the newest export in the game's InputBinds folder.
std::optional<std::filesystem::path> findGameBindsFile(const std::filesystem::path& nexusDir,
                                                       const std::filesystem::path& documentsDir);

}  // namespace rc::plugin
