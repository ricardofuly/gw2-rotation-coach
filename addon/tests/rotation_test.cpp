#include <doctest/doctest.h>
#include "core/rotation.hpp"
#include "helpers.hpp"

using namespace rc;

TEST_CASE("parses example rotation") {
  auto r = parseRotation(testdata("example.json"));
  REQUIRE(std::holds_alternative<Rotation>(r));
  const auto& rot = std::get<Rotation>(r);
  CHECK(rot.name == "Example demo (not a benchmark)");
  CHECK(rot.profession == "Elementalist");
  CHECK(rot.eliteSpec == 56u);
  CHECK(rot.opener.size() == 6);
  CHECK(rot.opener[5].optional);
  CHECK(rot.priority.size() == 5);
  CHECK(rot.priority[0].when[0].type == CondType::LastOf);
  CHECK(rot.priority[0].when[0].is == 5494u);
  CHECK(rot.pauseAfterMs == 3000u);
  CHECK(rot.restartOn.size() == 2);
  CHECK(rot.allSkills().count(5493));  // from lastOf group
}

TEST_CASE("rejects newer formatVersion") {
  auto r = parseRotation(R"({"formatVersion":2})");
  REQUIRE(std::holds_alternative<std::string>(r));
  CHECK(std::get<std::string>(r).find("newer version") != std::string::npos);
}

TEST_CASE("rejects unknown condition type") {
  std::string json = testdata("example.json");
  auto pos = json.find("\"lastOf\"");
  json.replace(pos, 8, "\"foo\"");
  CHECK(std::holds_alternative<std::string>(parseRotation(json)));
}

TEST_CASE("rejects malformed json without throwing") {
  CHECK(std::holds_alternative<std::string>(parseRotation("{not json")));
  CHECK(std::holds_alternative<std::string>(parseRotation(R"({"formatVersion":1})")));
}

TEST_CASE("reads the optional build code") {
  std::string json = testdata("example.json");
  json.replace(json.find("\"author\""), 8, "\"buildCode\": \"[&DQgnNi0VKh4mDwAA]\", \"author\"");
  auto r = parseRotation(json);
  REQUIRE(std::holds_alternative<Rotation>(r));
  CHECK(std::get<Rotation>(r).buildCode == "[&DQgnNi0VKh4mDwAA]");
}
