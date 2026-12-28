#include "pcrepp.hpp"
#include <catch2/catch_test_macros.hpp>
#include <concepts>
#include <cstddef>
#include <format>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#if defined(__cpp_lib_format) && __cpp_lib_format >= 201907L

#if defined(__cpp_lib_format_ranges) && __cpp_lib_format_ranges >= 202207L
static_assert(std::formattable<pcrepp::match_result, char>);
static_assert(std::formattable<pcrepp::nttp_match_result<"a">, char>);
static_assert(std::formattable<pcrepp::nttp_match_result<"a", false>, char>);
#endif

static_assert(
    std::same_as<decltype(std::declval<std::formatter<pcrepp::match_result> const&>().format(std::declval<pcrepp::match_result const&>(), std::declval<std::basic_format_context<char*, char>&>())),
                 char*>);
static_assert(std::same_as<decltype(std::declval<std::formatter<pcrepp::nttp_match_result<"a">> const&>().format(std::declval<pcrepp::nttp_match_result<"a"> const&>(),
                                                                                                                 std::declval<std::basic_format_context<char*, char>&>())),
                           char*>);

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

#if defined(__cpp_lib_format_ranges) && __cpp_lib_format_ranges >= 202207L
  CHECK(std::format("{}", std::vector<pcrepp::match_result>{*mr, pcrepp::match_result{}}) == R"(["[hello, hello]", "No Match"])");
#endif

  char buf[64]{};
  auto out = std::format_to(buf, "{}", *mr);
  out      = std::format_to(out, "|{}", *mr);
  *out     = '\0';
  CHECK(std::string_view{buf} == "[hello, hello]|[hello, hello]");

  auto const expected_right = std::string(20uz - expected.size(), ' ') + expected;
  char       buf2[16]{};
  auto const nres = std::format_to_n(buf2, std::ptrdiff_t{7}, "{:>20}", *mr);
  CHECK(nres.size == std::ptrdiff_t{20});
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
  CHECK(std::format("{:>{}.{}}", *res, 32, 7) == std::string(25uz, ' ') + expected.substr(0, 7));
  CHECK(std::format("{}", pcrepp::nttp_match_result<R"((\w+):(\d+))">{}) == "No Match");

  auto const nojit = pcrepp::find_unchecked<R"((\w+):(\d+))", false>("age:30");
  REQUIRE(nojit);
  CHECK(std::format("{}", *nojit) == expected);

  char buf[96]{};
  auto out = std::format_to(buf, "{}", *res);
  out      = std::format_to(out, "|{}", *res);
  *out     = '\0';
  CHECK(std::string_view{buf} == expected + "|" + expected);

  char       buf2[16]{};
  auto const nres = std::format_to_n(buf2, std::ptrdiff_t{7}, "{:>32}", *res);
  CHECK(nres.size == std::ptrdiff_t{32});
  CHECK(nres.out == buf2 + 7);
  CHECK(std::formatted_size("{:>32}", *res) == 32uz);

  auto const unmatched = pcrepp::find_unchecked<R"((\w+):(\d+))">("---");
  REQUIRE(unmatched);
  CHECK_FALSE(static_cast<bool>(*unmatched));
  CHECK(std::format("{:>10}", *unmatched) == "  No Match");
  CHECK(std::format("{:.2}", *unmatched) == "No");

  auto const& rref = *res;
  CHECK_THROWS_AS(std::vformat("{:d}", std::make_format_args(rref)), std::format_error);
}

#endif
