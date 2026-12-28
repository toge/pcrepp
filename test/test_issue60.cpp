#include "pcrepp.hpp"
#include <catch2/catch_test_macros.hpp>
#include <format>
#include <string>

TEST_CASE("issue #60: match_result formatter honors format specs and chains output", "[issue60][format]") {
  auto const ctx = pcrepp::context<>::create(R"((\w+))").value();
  auto const mr  = ctx.find("hello");
  REQUIRE(mr);
  REQUIRE(*mr);

  auto const expected = std::string{"[hello, hello]"};
  CHECK(std::format("{}", *mr) == expected);
  CHECK(std::format("{:>20}", *mr) == std::string(20uz - expected.size(), ' ') + expected);
  CHECK(std::format("<{}>", *mr) == "<" + expected + ">");
  CHECK(std::format("{:.5}", *mr) == expected.substr(0, 5));

  auto const unmatched = ctx.find("???");
  REQUIRE(unmatched);
  CHECK_FALSE(static_cast<bool>(*unmatched));
  CHECK(std::format("{:>10}", *unmatched) == "  No Match");
}

TEST_CASE("issue #60: nttp_match_result formatter honors format specs and chains output", "[issue60][format]") {
  auto const res = pcrepp::find_unchecked<R"((\w+):(\d+))">("age:30");
  REQUIRE(res);
  auto const expected = std::string{"[matched, age:30, age, 30]"};
  CHECK(std::format("{}", *res) == expected);
  CHECK(std::format("{:>32}", *res) == std::string(32uz - expected.size(), ' ') + expected);
  CHECK(std::format("<{}>", *res) == "<" + expected + ">");
  CHECK(std::format("{:.7}", *res) == expected.substr(0, 7));

  auto const unmatched = pcrepp::find_unchecked<R"((\w+):(\d+))">("---");
  REQUIRE(unmatched);
  CHECK_FALSE(static_cast<bool>(*unmatched));
  CHECK(std::format("{:>10}", *unmatched) == "  No Match");
}
