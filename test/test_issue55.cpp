#include "pcrepp.hpp"
#include <catch2/catch_test_macros.hpp>
#include <string_view>

namespace {
auto check_count(std::string_view const pattern, size_t const expected) -> void {
  auto const ctx = pcrepp::context<false>::create(pattern);
  REQUIRE(ctx.has_value());
  CHECK(pcrepp::detail::count_capture_groups(pattern) == expected);
  CHECK(ctx->capture_count() == expected);
}
}  // namespace

TEST_CASE("issue #55: count_capture_groups matches PCRE2 for comments and verb groups", "[issue55][capture_count]") {
  check_count(R"((?# ( )(a))", 1);
  check_count(R"((?#\)(a))", 1);
  check_count(R"((?#has (paren)(a)(b))", 2);
  check_count(R"((*pla:(a)))", 1);
  check_count(R"((*nla:(a)))", 1);
  check_count(R"((*plb:(a)))", 1);
  check_count(R"((*nlb:(a)))", 1);
  check_count(R"((*napla:(a)))", 1);
  check_count(R"((*naplb:(a)))", 1);
  check_count(R"((*atomic:(a)))", 1);
  check_count(R"((*sr:(a)))", 1);
  check_count(R"((*asr:(a)))", 1);
  check_count(R"((*script_run:(a)))", 1);
  check_count(R"((*atomic_script_run:(a)))", 1);
}

TEST_CASE("issue #55: count_capture_groups ignores parentheses in callout strings and empty class literals", "[issue55][capture_count]") {
  check_count(R"((?C"a(b)c")(a))", 1);
  check_count(R"((?C'a(b)c')(a))", 1);
  check_count(R"((?C"a(b)c")(?<n>a))", 1);
  check_count(R"([\Q\E]x](a))", 1);
  check_count(R"([\Q(a)\E](b))", 1);
  // PCRE2 は [\Q\E] の直後の ] をクラス終端と見なさない (パターン自体は未終端エラー)
  CHECK(pcrepp::detail::count_capture_groups(R"([\Q\E](a))") == 0);
}

TEST_CASE("issue #55: NTTP find accepts verb groups, comments and callout strings", "[issue55][nttp_find]") {
  auto const verb = pcrepp::find<R"((*atomic:(a)))">("a");
  REQUIRE(verb);
  CHECK(verb->matched);
  CHECK(verb->get<1>() == "a");
  CHECK(verb->get<2>() == "a");

  auto const lookahead = pcrepp::find<R"((*pla:(a)))">("a");
  REQUIRE(lookahead);
  CHECK(lookahead->matched);
  CHECK(lookahead->get<2>() == "a");

  auto const comment = pcrepp::find<R"((?# ( )(a))">("a");
  REQUIRE(comment);
  CHECK(comment->matched);
  CHECK(comment->get<1>() == "a");
  CHECK(comment->get<2>() == "a");

  auto const callout = pcrepp::find<R"((?C"a(b)c")(a))">("a");
  REQUIRE(callout);
  CHECK(callout->matched);
  CHECK(callout->get<1>() == "a");
  CHECK(callout->get<2>() == "a");
}
