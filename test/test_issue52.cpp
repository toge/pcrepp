#include "pcrepp.hpp"
#include <catch2/catch_test_macros.hpp>
#include <string>
#include <string_view>
#include <vector>

TEST_CASE("issue #52: detail::valid_match_offsets rejects malformed match offsets", "[issue52][offsets]") {
  using pcrepp::detail::valid_match_offsets;

  static_assert(valid_match_offsets(0uz, 0uz, 3uz, 3uz));
  CHECK(valid_match_offsets(0uz, 0uz, 0uz, 0uz));
  CHECK(valid_match_offsets(0uz, 0uz, 3uz, 3uz));
  CHECK(valid_match_offsets(1uz, 1uz, 1uz, 3uz));
  CHECK(valid_match_offsets(3uz, 3uz, 3uz, 3uz));
  CHECK_FALSE(valid_match_offsets(1uz, 0uz, 2uz, 3uz));  // min_pos > start
  CHECK_FALSE(valid_match_offsets(0uz, 2uz, 1uz, 3uz));  // start > end
  CHECK_FALSE(valid_match_offsets(0uz, 0uz, 4uz, 3uz));  // end > target
  CHECK_FALSE(valid_match_offsets(0uz, PCRE2_UNSET, 1uz, 3uz));
  CHECK_FALSE(valid_match_offsets(0uz, 0uz, PCRE2_UNSET, 3uz));
  CHECK_FALSE(valid_match_offsets(PCRE2_UNSET, 0uz, 1uz, 3uz));
  CHECK_FALSE(valid_match_offsets(0uz, PCRE2_UNSET, PCRE2_UNSET, 3uz));
  CHECK_FALSE(valid_match_offsets(0uz, 0uz, PCRE2_UNSET, PCRE2_UNSET));
}

TEST_CASE("issue #52: valid \\K matches still work in callback replace and split", "[issue52][k]") {
  SECTION("foo\\Kbar") {
    auto const ctx      = pcrepp::context<>::create(R"(foo\Kbar)").value();
    auto const replaced = ctx.replace("foobar", [](pcrepp::match_result const&) -> std::string { return "X"; });
    REQUIRE(replaced);
    CHECK(*replaced == "fooX");

    auto const parts = ctx.split("foobar");
    REQUIRE(parts);
    CHECK(*parts == std::vector<std::string_view>{"foo", ""});
#if PCREPP_HAS_GENERATOR
    auto seen = std::vector<std::string_view>{};
    for (auto const& token : ctx.split_view("foobar")) {
      REQUIRE(token);
      seen.push_back(*token);
    }
    CHECK(seen == std::vector<std::string_view>{"foo", ""});
#endif
  }

  SECTION("zero-width a\\K") {
    auto const ctx      = pcrepp::context<>::create(R"(a\K)").value();
    auto const replaced = ctx.replace("xa", [](pcrepp::match_result const&) -> std::string { return "X"; });
    REQUIRE(replaced);
    CHECK(*replaced == "xaX");

    auto const parts = ctx.split("xa");
    REQUIRE(parts);
    CHECK(*parts == std::vector<std::string_view>{"xa", ""});
#if PCREPP_HAS_GENERATOR
    auto seen = std::vector<std::string_view>{};
    for (auto const& token : ctx.split_view("xa")) {
      REQUIRE(token);
      seen.push_back(*token);
    }
    CHECK(seen == std::vector<std::string_view>{"xa", ""});
#endif
  }
}
