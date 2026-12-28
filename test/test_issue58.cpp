#include "pcrepp.hpp"
#include <catch2/catch_test_macros.hpp>
#include <string>

TEST_CASE("issue #58: context::match honors PCRE2_PARTIAL_HARD partial precedence", "[issue58][match]") {
  auto const ctx = pcrepp::context<false>::create("ab|a").value();

  auto const hard = ctx.match("a", PCRE2_PARTIAL_HARD);
  REQUIRE_FALSE(hard.has_value());
  CHECK(hard.error().find("code " + std::to_string(PCRE2_ERROR_PARTIAL)) != std::string::npos);

  auto const soft = ctx.match("a", PCRE2_PARTIAL_SOFT);
  REQUIRE(soft.has_value());
  CHECK(*soft);

  auto const jit      = pcrepp::context<true>::create("ab|a").value();
  auto const hard_jit = jit.match("a", PCRE2_PARTIAL_HARD);
  REQUIRE_FALSE(hard_jit.has_value());
  CHECK(hard_jit.error().find("code " + std::to_string(PCRE2_ERROR_PARTIAL)) != std::string::npos);

  auto const nttp = pcrepp::match<"ab|a">("a", PCRE2_PARTIAL_HARD);
  REQUIRE_FALSE(nttp.has_value());
  CHECK(nttp.error().find("code " + std::to_string(PCRE2_ERROR_PARTIAL)) != std::string::npos);
}

TEST_CASE("issue #58: PARTIAL_HARD keeps complete full-match semantics for ordered alternatives", "[issue58][match]") {
  auto const ctx = pcrepp::context<>::create("a|ab").value();
  auto const r   = ctx.match("ab", PCRE2_PARTIAL_HARD);
  REQUIRE(r.has_value());
  CHECK(*r);

  auto const complete = pcrepp::context<>::create("abc").value();
  auto const ok       = complete.match("abc", PCRE2_PARTIAL_HARD);
  REQUIRE(ok.has_value());
  CHECK(*ok);
}
