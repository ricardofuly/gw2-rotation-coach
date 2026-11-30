#include "game_binds.hpp"

#include <regex>
#include <unordered_map>

namespace fs = std::filesystem;

namespace rc::plugin {
namespace {

const std::unordered_map<int, const char*>& slotForAction() {
  static const std::unordered_map<int, const char*> m = {
      {17, "swap"},     {18, "weapon1"},  {19, "weapon2"},  {20, "weapon3"},     {21, "weapon4"},
      {22, "weapon5"},  {23, "heal"},     {24, "utility1"}, {25, "utility2"},    {26, "utility3"},
      {27, "elite"},    {28, "profession1"}, {29, "profession2"}, {30, "profession3"}, {31, "profession4"},
      {79, "profession5"}};
  return m;
}

/// The game's key code → key text. Letters and digits use their ASCII codes (as Windows virtual keys do).
std::optional<std::string> keyName(int code) {
  if ((code >= '0' && code <= '9') || (code >= 'A' && code <= 'Z')) return std::string(1, static_cast<char>(code));
  return std::nullopt;
}

std::optional<std::string> mouseName(const std::string& button) {
  if (button == "1") return "M3";
  if (button == "3") return "M4";
  if (button == "4") return "M5";
  return std::nullopt;  // left/right buttons are not skill keys
}

}  // namespace

std::map<std::string, std::string> parseGameBinds(std::string_view xml,
                                                  const std::map<std::string, std::string>& defaults) {
  std::map<std::string, std::string> out;
  static const std::regex actionRe(R"(<action\b([^>]*)>)");
  static const std::regex attrRe(R"re(([A-Za-z0-9_]+)\s*=\s*"([^"]*)")re");
  const std::string text(xml);
  for (auto it = std::sregex_iterator(text.begin(), text.end(), actionRe); it != std::sregex_iterator(); ++it) {
    std::map<std::string, std::string> a;
    const std::string body = (*it)[1].str();
    for (auto at = std::sregex_iterator(body.begin(), body.end(), attrRe); at != std::sregex_iterator(); ++at)
      a[(*at)[1].str()] = (*at)[2].str();
    int id = -1;
    try { id = std::stoi(a.count("id") ? a["id"] : "-1"); } catch (...) { continue; }
    auto slot = slotForAction().find(id);
    if (slot == slotForAction().end()) continue;

    // One bind ("device", "button", "mod" + suffix); nullopt when unbound or not a known key.
    auto bind = [&a](const std::string& sfx) -> std::optional<std::string> {
      const std::string device = a["device" + sfx];
      std::optional<std::string> key;
      try {
        if (device == "Keyboard") key = keyName(std::stoi(a["button" + sfx]));
        else if (device == "Mouse") key = mouseName(a["button" + sfx]);
      } catch (...) { return std::nullopt; }
      if (!key) return std::nullopt;
      int mod = 0;
      try { if (a.count("mod" + sfx)) mod = std::stoi(a["mod" + sfx]); } catch (...) {}
      std::string label;
      if (mod & 1) label += "Shift+";
      if (mod & 2) label += "Ctrl+";
      if (mod & 4) label += "Alt+";
      return label + *key;
    };

    std::optional<std::string> primary;
    if (a.count("device")) primary = bind("");
    else if (auto d = defaults.find(slot->second); d != defaults.end()) primary = d->second;
    std::optional<std::string> secondary = a.count("device2") ? bind("2") : std::nullopt;
    if (primary && secondary) out[slot->second] = *primary + " / " + *secondary;
    else if (primary) out[slot->second] = *primary;
    else if (secondary) out[slot->second] = *secondary;
  }
  return out;
}

std::optional<fs::path> findGameBindsFile(const fs::path& nexusDir, const fs::path& documentsDir) {
  std::error_code ec;
  const fs::path nexus = nexusDir / "GameBinds.xml";
  if (fs::is_regular_file(nexus, ec)) return nexus;
  std::optional<fs::path> newest;
  fs::file_time_type newestTime{};
  const fs::path dir = documentsDir / "Guild Wars 2" / "InputBinds";
  for (auto it = fs::directory_iterator(dir, ec); !ec && it != fs::directory_iterator(); it.increment(ec)) {
    std::error_code fec;
    if (!it->is_regular_file(fec) || it->path().extension() != ".xml") continue;
    auto t = it->last_write_time(fec);
    if (!fec && (!newest || t > newestTime)) { newest = it->path(); newestTime = t; }
  }
  return newest;
}

}  // namespace rc::plugin
