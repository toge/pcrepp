#include "pcrepp.hpp"
#include <catch2/catch_test_macros.hpp>
#include <string>
#include <string_view>

namespace {
auto check_count(std::string_view const pattern, size_t const expected) -> void {
  INFO("pattern: " << std::string{pattern});
  auto const ctx = pcrepp::context<false>::create(pattern);
  REQUIRE(ctx.has_value());
  CHECK(pcrepp::detail::count_capture_groups(pattern) == expected);
  CHECK(ctx->capture_count() == expected);
}
}  // namespace

TEST_CASE("issue #55: count_capture_groups matches PCRE2 for comments and verb groups", "[issue55][capture_count]") {
  check_count(R"P((?# ( )(a))P", 1);
  check_count(R"P((?#\)(a))P", 1);
  check_count(R"P((?#has (paren)(a)(b))P", 2);
  check_count(R"P((*pla:(a)))P", 1);
  check_count(R"P((*nla:(a)))P", 1);
  check_count(R"P((*plb:(a)))P", 1);
  check_count(R"P((*nlb:(a)))P", 1);
  check_count(R"P((*napla:(a)))P", 1);
  check_count(R"P((*naplb:(a)))P", 1);
  check_count(R"P((*atomic:(a)))P", 1);
  check_count(R"P((*sr:(a)))P", 1);
  check_count(R"P((*asr:(a)))P", 1);
  check_count(R"P((*script_run:(a)))P", 1);
  check_count(R"P((*atomic_script_run:(a)))P", 1);
  check_count(R"P((*positive_lookahead:(a)))P", 1);
  check_count(R"P((*negative_lookahead:(a)))P", 1);
  check_count(R"P((*positive_lookbehind:(a)))P", 1);
  check_count(R"P((*negative_lookbehind:(a)))P", 1);
  check_count(R"P((*non_atomic_positive_lookahead:(a)))P", 1);
  check_count(R"P((*non_atomic_positive_lookbehind:(a)))P", 1);
  check_count(R"P((a)(*scan_substring:(1)a)(b))P", 2);
  check_count(R"P((a)(*scs:(1)a)(b))P", 2);
  check_count(R"P((a)(*scs:(1)(b)))P", 2);
  check_count(R"P((?<n>a)(*scs:(<n>)(b)))P", 2);
  check_count(R"P((?<n>a)(*scs:('n')(b)))P", 2);
  check_count(R"P((?|(*scs:(1)(a)|(b))|(c)))P", 2);
  check_count(R"P((?n:(*positive_lookahead:(a))(b)))P", 0);
  check_count(R"P((?|(*atomic:(a)|(b))|(c)))P", 2);
  check_count(R"P((?|(a)(*scan_substring:(1)a)|(b)(c)))P", 2);
  check_count(R"P((?<*a))P", 0);
  check_count(R"P((?<*(a)))P", 1);
  check_count(R"P((?|(?<*(a))|(b)))P", 1);

  // (*VERB) の引数は最初の ')' で終端する
  check_count(R"P((*MARK:foo(bar)(a))P", 1);
  check_count(R"P((*:a(b)(c))P", 1);
}

TEST_CASE("issue #55: count_capture_groups ignores parentheses in callout strings and empty class literals", "[issue55][capture_count]") {
  check_count(R"P((?C"a(b)c")(a))P", 1);
  check_count(R"P((?C'a(b)c')(a))P", 1);
  check_count(R"P((?C"a(b)c")(?<n>a))P", 1);
  check_count(R"P((?C"a""(b)""c")(a))P", 1);
  check_count(R"P((?C'a''(b)''c')(a))P", 1);
  check_count(R"P((?C`a(b)c`)(a))P", 1);
  check_count(R"P((?C{a(b)c})(a))P", 1);
  check_count(R"P((?C^a(b)c^)(a))P", 1);
  check_count(R"P((?C%a(b)c%)(a))P", 1);
  check_count(R"P((?C#a(b)c#)(a))P", 1);
  check_count(R"P((?C$a(b)c$)(a))P", 1);
  check_count(R"P((?C{a}}b})(a))P", 1);
  check_count(R"P((?C"a""")(a))P", 1);
  check_count(R"P((?C{a}}})(a))P", 1);
  check_count(R"P((?C"")(a))P", 1);
  check_count(R"P((?x)(?C#a(b)c#)(a))P", 1);
  check_count(R"P((?|(?C{a)b})(c)|(d)))P", 1);
  check_count(R"P((?|(?C"a)b")(c)|(d)))P", 1);

  check_count(R"P([\Q\E]x](a))P", 1);
  check_count(R"P([\Q(a)\E](b))P", 1);
  check_count(R"P([\Q\E](a)](b))P", 1);
  check_count(R"P([^\Q\E](a)](b))P", 1);
  check_count(R"P([^\Q\E]x](a))P", 1);
  check_count(R"P([\E](a)](b))P", 1);
  check_count(R"P([^\E](a)](b))P", 1);
  check_count(R"P([\Q\E^](a)](b))P", 1);
  check_count(R"P([\E^](a)](b))P", 1);
  check_count(R"P([^^](a))P", 1);
  check_count(R"P([^\Q\E^](a))P", 1);
  check_count(R"P([\Q\E^^](a))P", 1);
  check_count(R"P([\E^^](a))P", 1);
  check_count(R"P([^\Q\E^](a)](b))P", 2);
  check_count(R"P([\Q\E^a])P", 0);

  // 空 \Q\E 直後の ^ は否定修飾子として働く
  auto const negated = pcrepp::context<false>::create(R"P([\Q\E^a])P");
  REQUIRE(negated);
  auto const match = negated->find("a");
  REQUIRE(match);
  CHECK_FALSE(static_cast<bool>(*match));

  // PCRE2 は [\Q\E] の直後の ] をクラス終端と見なさない (パターン自体は未終端エラー)
  CHECK(pcrepp::detail::count_capture_groups(R"P([\Q\E](a))P") == 0);
  CHECK_FALSE(pcrepp::context<false>::create(R"P([\Q\E](a))P").has_value());
}

TEST_CASE("issue #55: NTTP find accepts verb groups, comments and callout strings", "[issue55][nttp_find]") {
  auto const verb = pcrepp::find<R"P((*atomic:(a)))P">("a");
  REQUIRE(verb);
  CHECK(verb->matched);
  CHECK(verb->get<1>() == "a");
  CHECK(verb->get<2>() == "a");

  auto const lookahead = pcrepp::find<R"P((*pla:(a)))P">("a");
  REQUIRE(lookahead);
  CHECK(lookahead->matched);
  CHECK(lookahead->get<2>() == "a");

  auto const comment = pcrepp::find<R"P((?# ( )(a))P">("a");
  REQUIRE(comment);
  CHECK(comment->matched);
  CHECK(comment->get<1>() == "a");
  CHECK(comment->get<2>() == "a");

  auto const callout = pcrepp::find<R"P((?C"a(b)c")(a))P">("a");
  REQUIRE(callout);
  CHECK(callout->matched);
  CHECK(callout->get<1>() == "a");
  CHECK(callout->get<2>() == "a");
}
