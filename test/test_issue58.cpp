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

TEST_CASE("issue #58: PARTIAL_HARD nomatch, fallback and error branches", "[issue58][match]") {
  using namespace pcrepp;

  auto const ctx = pcrepp::context<>::create("ab|a").value();
  auto const no  = ctx.match("z", PCRE2_PARTIAL_HARD);
  REQUIRE(no.has_value());
  CHECK_FALSE(*no);

  auto const empty = ctx.match("", PCRE2_PARTIAL_HARD);
  REQUIRE(empty.has_value());
  CHECK_FALSE(*empty);

  auto const fallback_miss = pcrepp::context<>::create("a|b").value().match("ab", PCRE2_PARTIAL_HARD);
  REQUIRE(fallback_miss.has_value());
  CHECK_FALSE(*fallback_miss);

  auto const combined = ctx.match("a", PCRE2_PARTIAL_HARD | PCRE2_PARTIAL_SOFT);
  REQUIRE_FALSE(combined.has_value());
  CHECK(combined.error().find("code " + std::to_string(PCRE2_ERROR_PARTIAL)) != std::string::npos);

  // 量指定子 a+ は入力末尾で延長可能なため PARTIAL_HARD では部分一致エラーになる
  auto const quant = pcrepp::context<>::create("a+").value().match("a", PCRE2_PARTIAL_HARD);
  REQUIRE_FALSE(quant.has_value());
  CHECK(quant.error().find("code " + std::to_string(PCRE2_ERROR_PARTIAL)) != std::string::npos);

  auto const regex = R"(ab|a)"_re.match("a", PCRE2_PARTIAL_HARD);
  REQUIRE_FALSE(regex.has_value());
  CHECK(regex.error().find("code " + std::to_string(PCRE2_ERROR_PARTIAL)) != std::string::npos);

  auto const nttp_nojit = pcrepp::match<"ab|a", false>("a", PCRE2_PARTIAL_HARD);
  REQUIRE_FALSE(nttp_nojit.has_value());
  CHECK(nttp_nojit.error().find("code " + std::to_string(PCRE2_ERROR_PARTIAL)) != std::string::npos);
}

TEST_CASE("issue #58: PARTIAL_HARD updates match_result state", "[issue58][match]") {
  auto const           ctx = pcrepp::context<>::create("ab|a").value();
  pcrepp::match_result mr{ctx};

  auto const first = ctx.match("a", mr, PCRE2_PARTIAL_SOFT);
  REQUIRE(first.has_value());
  CHECK(*first);
  CHECK(static_cast<bool>(mr));

  auto const hard = ctx.match("a", mr, PCRE2_PARTIAL_HARD);
  REQUIRE_FALSE(hard.has_value());
  CHECK_FALSE(static_cast<bool>(mr));

  auto const           order = pcrepp::context<>::create("a|ab").value();
  pcrepp::match_result mr2{order};
  auto const           soft_short = order.match("a", mr2, PCRE2_PARTIAL_SOFT);
  REQUIRE(soft_short.has_value());
  CHECK(*soft_short);
  CHECK(mr2[0] == "a");

  auto const hard_full = order.match("ab", mr2, PCRE2_PARTIAL_HARD);
  REQUIRE(hard_full.has_value());
  CHECK(*hard_full);
  CHECK(mr2[0] == "ab");
}
