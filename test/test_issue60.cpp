#include "pcrepp.hpp"
#include <catch2/catch_test_macros.hpp>
#include <format>
#include <string>
#include <vector>

static_assert(std::formattable<pcrepp::match_result, char>);
static_assert(std::formattable<pcrepp::nttp_match_result<"a">, char>);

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
  CHECK(std::format("{:<20}", *mr) == expected + std::string(20uz - expected.size(), ' '));
  CHECK(std::format("{:*^20}", *mr) == "***" + expected + "***");
  CHECK(std::format("{:>{}.{}}", *mr, 20, 5) == std::string(15uz, ' ') + expected.substr(0, 5));
  CHECK(std::format("{}", pcrepp::match_result{}) == "No Match");
  CHECK(std::format("{}", std::vector<pcrepp::match_result>{*mr}).find("[hello, hello]") != std::string::npos);

  char buf[64]{};
  auto out = std::format_to(buf, "{}", *mr);
  out      = std::format_to(out, "|{}", *mr);
  *out     = '\0';
  CHECK(std::string_view{buf} == "[hello, hello]|[hello, hello]");

  auto const expected_right = std::string(20uz - expected.size(), ' ') + expected;
  char       buf2[16]{};
  auto const nres = std::format_to_n(buf2, 7uz, "{:>20}", *mr);
  CHECK(nres.size == 20uz);
  CHECK(nres.out == buf2 + 7);
  CHECK(std::string_view{buf2, 7} == expected_right.substr(0, 7));
  CHECK(std::formatted_size("{:>20}", *mr) == 20uz);

  auto const unmatched = ctx.find("???");
  REQUIRE(unmatched);
  CHECK_FALSE(static_cast<bool>(*unmatched));
  CHECK(std::format("{:>10}", *unmatched) == "  No Match");
  CHECK(std::format("{:.2}", *unmatched) == "No");

  auto const& mref = *mr;
  CHECK_THROWS_AS(std::vformat("{:d}", std::make_format_args(mref)), std::format_error);
}

TEST_CASE("issue #60: nttp_match_result formatter honors format specs and chains output", "[issue60][format]") {
  auto const res = pcrepp::find_unchecked<R"((\w+):(\d+))">("age:30");
  REQUIRE(res);
  auto const expected = std::string{"[matched, age:30, age, 30]"};
  CHECK(std::format("{}", *res) == expected);
  CHECK(std::format("{:>32}", *res) == std::string(32uz - expected.size(), ' ') + expected);
  CHECK(std::format("<{}>", *res) == "<" + expected + ">");
  CHECK(std::format("{:.7}", *res) == expected.substr(0, 7));
  CHECK(std::format("{:<32}", *res) == expected + std::string(32uz - expected.size(), ' '));
  auto const pad = 32uz - expected.size();
  CHECK(std::format("{:*^32}", *res) == std::string(pad / 2uz, '*') + expected + std::string(pad - pad / 2uz, '*'));

  char buf[96]{};
  auto out = std::format_to(buf, "{}", *res);
  out      = std::format_to(out, "|{}", *res);
  *out     = '\0';
  CHECK(std::string_view{buf} == expected + "|" + expected);

  auto const unmatched = pcrepp::find_unchecked<R"((\w+):(\d+))">("---");
  REQUIRE(unmatched);
  CHECK_FALSE(static_cast<bool>(*unmatched));
  CHECK(std::format("{:>10}", *unmatched) == "  No Match");
  CHECK(std::format("{:.2}", *unmatched) == "No");
}
