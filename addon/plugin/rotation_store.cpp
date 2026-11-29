#include "rotation_store.hpp"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <nlohmann/json.hpp>
#include <sstream>
#include "core/share_code.hpp"

namespace fs = std::filesystem;

namespace rc::plugin {
namespace {

std::optional<std::string> readText(const fs::path& p) {
  std::ifstream f(p, std::ios::binary);
  if (!f) return std::nullopt;
  std::stringstream ss;
  ss << f.rdbuf();
  return ss.str();
}

bool writeText(const fs::path& p, const std::string& s) {
  std::error_code ec;
  fs::create_directories(p.parent_path(), ec);
  std::ofstream f(p, std::ios::binary | std::ios::trunc);
  if (!f) return false;
  f << s;
  return static_cast<bool>(f);
}

std::string sanitize(const std::string& name) {
  std::string out;
  for (char c : name) {
    unsigned char u = static_cast<unsigned char>(c);
    if (std::isalnum(u)) out.push_back(static_cast<char>(std::tolower(u)));
    else if (!out.empty() && out.back() != '-') out.push_back('-');
  }
  while (!out.empty() && out.back() == '-') out.pop_back();
  if (out.size() > 60) out.resize(60);
  return out.empty() ? "rotation" : out;
}

/// Only "<a>/<b>/<c>.json" made of [a-z0-9-_.] segments, no "..".
bool safeIndexPath(const std::string& p) {
  if (p.empty() || p.size() > 200 || p.front() == '/' || p.find("..") != std::string::npos) return false;
  if (p.size() < 5 || p.substr(p.size() - 5) != ".json") return false;
  for (char c : p)
    if (!(std::isalnum(static_cast<unsigned char>(c)) || c == '/' || c == '-' || c == '_' || c == '.')) return false;
  return true;
}

}  // namespace

RotationStore::RotationStore(fs::path dir, HttpGet get) : dir_(std::move(dir)), get_(std::move(get)) {
  std::error_code ec;
  fs::create_directories(dir_, ec);
}

std::vector<StoredRotation> RotationStore::list() const {
  std::vector<StoredRotation> out;
  std::vector<std::string> errors;
  std::error_code ec;
  for (auto it = fs::recursive_directory_iterator(dir_, fs::directory_options::skip_permission_denied, ec);
       !ec && it != fs::recursive_directory_iterator(); it.increment(ec)) {
    std::error_code fec;
    if (!it->is_regular_file(fec) || fec || it->path().extension() != ".json" || it->path().filename() == "index.json") continue;
    auto text = readText(it->path());
    if (!text) continue;
    auto r = parseRotation(*text);
    if (auto* rot = std::get_if<Rotation>(&r)) out.push_back({it->path(), std::move(*rot)});
    else {
      std::error_code rec;
      auto rel = fs::relative(it->path(), dir_, rec).generic_u8string();
      errors.push_back(std::string(rel.begin(), rel.end()) + ": " + std::get<std::string>(r));
    }
  }
  std::sort(out.begin(), out.end(), [](const auto& a, const auto& b) { return a.rotation.name < b.rotation.name; });
  std::lock_guard lock(mutex_);
  errors_ = std::move(errors);
  return out;
}

std::vector<StoredRotation> RotationStore::forSpec(const std::string& profession, std::optional<uint32_t> eliteSpec) const {
  std::vector<StoredRotation> out;
  for (auto& s : list())
    if (s.rotation.profession == profession && s.rotation.eliteSpec == eliteSpec) out.push_back(std::move(s));
  return out;
}

Result<StoredRotation> RotationStore::importCode(std::string_view code) {
  auto json = shareCodeToJson(code);
  if (auto* err = std::get_if<std::string>(&json)) return *err;
  const std::string& text = std::get<JsonText>(json).text;
  auto parsed = parseRotation(text);
  if (auto* err = std::get_if<std::string>(&parsed)) return *err;
  auto& rot = std::get<Rotation>(parsed);
  fs::path file = dir_ / "imported" / (sanitize(rot.name) + ".json");
  if (!writeText(file, text)) return std::string("Could not save the rotation file.");
  return StoredRotation{file, std::move(rot)};
}

UpdateReport RotationStore::updateFromIndex(const std::string& baseUrl) {
  UpdateReport report;
  auto indexText = get_(baseUrl + "rotations/index.json");
  if (!indexText) { report.error = "Could not download the community index."; return report; }
  auto index = nlohmann::json::parse(*indexText, nullptr, false);
  if (index.is_discarded() || !index.contains("rotations") || !index["rotations"].is_array()) {
    report.error = "Community index is invalid.";
    return report;
  }
  for (const auto& entry : index["rotations"]) {
    const std::string path = entry.contains("path") && entry["path"].is_string() ? entry["path"].get<std::string>() : "";
    if (!safeIndexPath(path)) { ++report.failed; continue; }
    auto text = get_(baseUrl + "rotations/" + path);
    if (!text || !std::holds_alternative<Rotation>(parseRotation(*text))) { ++report.failed; continue; }
    fs::path file = dir_ / "community" / fs::path(path);
    auto existing = readText(file);
    if (existing && *existing == *text) continue;
    if (!writeText(file, *text)) { ++report.failed; continue; }
    existing ? ++report.updated : ++report.added;
  }
  return report;
}

std::vector<std::string> RotationStore::lastErrors() const {
  std::lock_guard lock(mutex_);
  return errors_;
}

}  // namespace rc::plugin
