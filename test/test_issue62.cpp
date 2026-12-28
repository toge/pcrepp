#include "pcrepp.hpp"
#include <catch2/catch_test_macros.hpp>
#include <string>
#include <string_view>
#include <vector>

TEST_CASE("issue #62: match and split reuse TLS match data across patterns", "[issue62][tls]") {
  auto const big   = pcrepp::context<>::create(R"((a)(b)(c))").value();
  auto const small = pcrepp::context<>::create("(a)").value();

  CHECK(*big.match("abc"));
  CHECK(*small.match("a"));
  CHECK(*big.match("abc"));
  CHECK(*small.match("a"));

  auto const case_ctx = pcrepp::context<>::create("a").value();
  auto const parts    = case_ctx.split("Aa", PCRE2_CASELESS);
  REQUIRE(parts);
  CHECK(*parts == std::vector<std::string_view>{"", "", ""});
}

TEST_CASE("issue #62: uncompiled context reports errors for match and split", "[issue62][errors]") {
  auto const empty = pcrepp::context<>{};

  auto const m = empty.match("a");
  REQUIRE_FALSE(m.has_value());
  CHECK(m.error().find("Not compiled") != std::string::npos);

  auto const sp = empty.split("a");
  REQUIRE_FALSE(sp.has_value());
  CHECK(sp.error().find("Not compiled") != std::string::npos);
}
