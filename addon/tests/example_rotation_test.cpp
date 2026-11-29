#include <doctest/doctest.h>
#include "core/rotation.hpp"
#include "helpers.hpp"

TEST_CASE("bundled example rotations decode in the addon") {
  auto code = readFile(std::string(RC_TESTDATA) + "/../../examples/power-harbinger-gs-spear.sharecode.txt");
  auto r = rc::decodeShareCode(code);
  REQUIRE(std::holds_alternative<rc::Rotation>(r));
  CHECK(std::get<rc::Rotation>(r).eliteSpec == 64u);
  CHECK(std::get<rc::Rotation>(r).opener.size() == 15);
}
