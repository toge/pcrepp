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

  auto const case_ctx   = pcrepp::context<>::create("a", PCRE2_CASELESS).value();
  auto const case_parts = case_ctx.split("Aa");
  REQUIRE(case_parts);
  CHECK(*case_parts == std::vector<std::string_view>{"", "", ""});

  // 実行時オプション (PCRE2_NOTBOL) が複数マッチの各反復に伝播する
  auto const line_ctx     = pcrepp::context<>::create("^a", PCRE2_MULTILINE).value();
  auto const noteol_parts = line_ctx.split("a\na\na", PCRE2_NOTBOL);
  REQUIRE(noteol_parts);
  CHECK(*noteol_parts == std::vector<std::string_view>{"a\n", "\n", ""});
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
