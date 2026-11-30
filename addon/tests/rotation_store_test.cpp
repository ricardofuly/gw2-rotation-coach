#include <doctest/doctest.h>
#include <atomic>
#include <chrono>
#include <filesystem>
#include <map>
#include "helpers.hpp"
#include "rotation_store.hpp"
#include "skill_db.hpp"

using namespace rc;
using namespace rc::plugin;
namespace fs = std::filesystem;

namespace {
fs::path tempDir() {
  static std::atomic<int> n{0};
  auto p = fs::temp_directory_path() / ("rc_test_" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + "_" + std::to_string(n++));
  fs::remove_all(p);
  fs::create_directories(p);
  return p;
}
void write(const fs::path& p, const std::string& s) {
  fs::create_directories(p.parent_path());
  std::ofstream(p, std::ios::binary) << s;
}
std::string code() {
  auto s = testdata("example.sharecode.txt");
  while (!s.empty() && (s.back() == '\n' || s.back() == '\r')) s.pop_back();
  return s;
}
std::string withName(std::string json, const std::string& name) {
  auto pos = json.find("Example demo (not a benchmark)");
  return json.replace(pos, 30, name);
}
HttpGet noHttp() { return [](const std::string&) -> std::optional<std::string> { return std::nullopt; }; }
}  // namespace

TEST_CASE("lists valid files and skips invalid ones with error") {
  auto dir = tempDir();
  write(dir / "a.json", testdata("example.json"));
  write(dir / "sub" / "bad.json", "{oops");
  RotationStore store(dir, noHttp());
  auto list = store.list();
  REQUIRE(list.size() == 1);
  CHECK(list[0].rotation.name == "Example demo (not a benchmark)");
  REQUIRE(store.lastErrors().size() == 1);
  CHECK(store.lastErrors()[0].find("bad.json") != std::string::npos);
}

TEST_CASE("forSpec filters by profession and eliteSpec") {
  auto dir = tempDir();
  write(dir / "weaver.json", testdata("example.json"));
  std::string core = testdata("example.json");
  core.replace(core.find("\"eliteSpec\": 56"), 15, "\"eliteSpec\": null");
  write(dir / "core.json", withName(core, "Core ele rotation............."));
  RotationStore store(dir, noHttp());
  CHECK(store.forSpec("Elementalist", 56u).size() == 1);
  auto c = store.forSpec("Elementalist", std::nullopt);
  REQUIRE(c.size() == 1);
  CHECK(c[0].rotation.name == "Core ele rotation.............");
  CHECK(store.forSpec("Guardian", 62u).empty());
}

TEST_CASE("importCode writes file and rejects bad code with message") {
  auto dir = tempDir();
  RotationStore store(dir, noHttp());
  auto ok = store.importCode(code());
  REQUIRE(std::holds_alternative<StoredRotation>(ok));
  CHECK(fs::exists(std::get<StoredRotation>(ok).file));
  CHECK(std::get<StoredRotation>(ok).file.parent_path().filename() == "imported");
  CHECK(store.list().size() == 1);
  auto bad = store.importCode("hello");
  REQUIRE(std::holds_alternative<std::string>(bad));
  CHECK(std::get<std::string>(bad).find("GW2RC1:") != std::string::npos);
}

TEST_CASE("update adds new and updates changed rotations from index") {
  auto dir = tempDir();
  std::map<std::string, std::string> web = {
      {"https://x/rotations/index.json", R"({"generated":"2026-11-29","rotations":[{"path":"elementalist/weaver/a.json"}]})"},
      {"https://x/rotations/elementalist/weaver/a.json", testdata("example.json")},
  };
  HttpGet get = [&](const std::string& url) -> std::optional<std::string> {
    auto it = web.find(url);
    if (it == web.end()) return std::nullopt;
    return it->second;
  };
  RotationStore store(dir, get);
  auto r1 = store.updateFromIndex("https://x/");
  CHECK(r1.added == 1);
  CHECK(r1.updated == 0);
  CHECK(r1.error.empty());
  CHECK(fs::exists(dir / "community" / "elementalist" / "weaver" / "a.json"));

  web["https://x/rotations/elementalist/weaver/a.json"] = withName(testdata("example.json"), "Renamed rotation..............");
  auto r2 = store.updateFromIndex("https://x/");
  CHECK(r2.added == 0);
  CHECK(r2.updated == 1);
  auto r3 = store.updateFromIndex("https://x/");
  CHECK(r3.updated == 0);
}

TEST_CASE("update rejects unsafe paths and invalid files") {
  auto dir = tempDir();
  std::map<std::string, std::string> web = {
      {"https://x/rotations/index.json",
       R"({"rotations":[{"path":"../../evil.json"},{"path":"elementalist/weaver/bad.json"}]})"},
      {"https://x/rotations/elementalist/weaver/bad.json", "{nope"},
  };
  HttpGet get = [&](const std::string& url) -> std::optional<std::string> {
    auto it = web.find(url);
    return it == web.end() ? std::nullopt : std::optional<std::string>(it->second);
  };
  RotationStore store(dir, get);
  auto r = store.updateFromIndex("https://x/");
  CHECK(r.failed == 2);
  CHECK_FALSE(fs::exists(dir.parent_path() / "evil.json"));
}

TEST_CASE("update with HTTP failure keeps existing files and reports error") {
  auto dir = tempDir();
  write(dir / "community" / "x.json", testdata("example.json"));
  RotationStore store(dir, noHttp());
  auto r = store.updateFromIndex("https://x/");
  CHECK_FALSE(r.error.empty());
  CHECK(fs::exists(dir / "community" / "x.json"));
  CHECK(store.list().size() == 1);
}

TEST_CASE("SkillDb fetches only missing ids and uses cache when HTTP fails") {
  auto dir = tempDir();
  std::vector<std::string> calls;
  HttpGet get = [&](const std::string& url) -> std::optional<std::string> {
    calls.push_back(url);
    return R"([{"id":5,"name":"Flame Uprising","icon":"https://render/5.png","slot":"Weapon_2","facts":[{"type":"Recharge","value":8},{"type":"Damage","hit_count":1}]},
               {"id":7,"name":"Searing Slash","icon":"https://render/7.png"}])";
  };
  {
    SkillDb db(dir, get);
    db.ensure({5, 7});
    REQUIRE(calls.size() == 1);
    CHECK(calls[0].find("ids=5,7") != std::string::npos);
    CHECK(db.baseRechargeMs(5) == 8000u);
    CHECK_FALSE(db.baseRechargeMs(7).has_value());
    CHECK(db.iconUrl(5) == "https://render/5.png");
    CHECK(db.shortName(7) == "Searing Slash");
    CHECK(db.slot(5) == "weapon2");
    CHECK(db.slot(7).empty());
    CHECK(db.dealsDamage(5));
    CHECK_FALSE(db.dealsDamage(7));
    db.ensure({5});
    CHECK(calls.size() == 1);  // nothing missing
  }
  SkillDb offline(dir, noHttp());  // loads cache from disk
  offline.ensure({5, 7});
  CHECK(offline.baseRechargeMs(5) == 8000u);
  CHECK(offline.dealsDamage(5));  // persisted in the cache
  CHECK(offline.shortName(999) == "#999");
}

TEST_CASE("corrupted skill cache entries do not throw") {
  auto dir = tempDir();
  write(dir / "skills_v2.json", R"({"5": 3, "6": {"name": 7, "icon": null}, "abc": {}})");
  CHECK_NOTHROW(SkillDb(dir, noHttp()));
  SkillDb db(dir, noHttp());
  CHECK(db.shortName(5) == "#5");
}

TEST_CASE("API entries with wrong field types are skipped without throwing") {
  auto dir = tempDir();
  HttpGet get = [](const std::string&) -> std::optional<std::string> {
    return R"([{"id":5,"name":5,"icon":["x"]},{"id":6,"name":"Ok","icon":"https://render/6.png"}])";
  };
  SkillDb db(dir, get);
  CHECK_NOTHROW(db.ensure({5, 6}));
  CHECK(db.shortName(6) == "Ok");
}
