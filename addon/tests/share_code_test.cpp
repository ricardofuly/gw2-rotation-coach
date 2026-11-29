#include <doctest/doctest.h>
#include "core/rotation.hpp"
#include "helpers.hpp"

using namespace rc;

static std::string vector() {
  auto s = testdata("example.sharecode.txt");
  while (!s.empty() && (s.back() == '\n' || s.back() == '\r')) s.pop_back();
  return s;
}

TEST_CASE("decodes shared test vector") {
  auto fromCode = decodeShareCode(vector());
  auto fromJson = parseRotation(testdata("example.json"));
  REQUIRE(std::holds_alternative<Rotation>(fromCode));
  REQUIRE(std::holds_alternative<Rotation>(fromJson));
  const auto& a = std::get<Rotation>(fromCode);
  const auto& b = std::get<Rotation>(fromJson);
  CHECK(a.name == b.name);
  CHECK(a.opener.size() == b.opener.size());
  CHECK(a.priority.size() == b.priority.size());
}

TEST_CASE("share code ignores whitespace and newlines") {
  auto code = vector();
  std::string messy = "  " + code.substr(0, 15) + "\r\n" + code.substr(15) + "\n ";
  CHECK(std::holds_alternative<Rotation>(decodeShareCode(messy)));
}

TEST_CASE("rejects missing prefix") {
  auto r = decodeShareCode(vector().substr(7));
  REQUIRE(std::holds_alternative<std::string>(r));
  CHECK(std::get<std::string>(r).find("GW2RC1:") != std::string::npos);
}

TEST_CASE("rejects corrupted base64 and deflate") {
  CHECK(std::holds_alternative<std::string>(decodeShareCode("GW2RC1:!!!")));
  CHECK(std::holds_alternative<std::string>(decodeShareCode("GW2RC1:AAAAAAAAAAAA")));
  CHECK(std::holds_alternative<std::string>(decodeShareCode("GW2RC1:")));
}
