#include "pcrepp.hpp"
#include <catch2/catch_test_macros.hpp>
#include <concepts>
#include <string>
#include <string_view>

namespace {
// PCRE2 10.50 では NULL + 長さ 0 が許容されるため E2E テストだけでは回帰を検知できない。
// サポート下限の PCRE2 10.49 互換の契約を直接検証する。
static_assert(noexcept(pcrepp::detail::to_pcre2_sptr(std::string_view{})));
static_assert(std::same_as<decltype(pcrepp::detail::to_pcre2_sptr(std::string_view{})), PCRE2_SPTR8>);
}  // namespace

TEST_CASE("issue #54: default-constructed string_view is accepted by PCRE2 APIs", "[issue54][null]") {
  auto const empty = std::string_view{};
  REQUIRE(empty.data() == nullptr);

  SECTION("compile empty pattern") {
    auto ctx = pcrepp::context<>::create(empty);
    REQUIRE(ctx);
    auto const result = ctx->find(empty);
    REQUIRE(result);
    CHECK(static_cast<bool>(*result));
  }

  SECTION("find with null-data target") {
    auto const ctx    = pcrepp::context<>::create("a").value();
    auto const result = ctx.find(empty);
    REQUIRE(result);
    CHECK_FALSE(static_cast<bool>(*result));
  }

  SECTION("replace with null-data target and replacement") {
    auto const ctx      = pcrepp::context<>::create("a").value();
    auto const no_match = ctx.replace(empty, "x");
    REQUIRE(no_match);
    CHECK(no_match->empty());

    auto const pattern = pcrepp::context<>::create("b").value();
    auto const removal = pattern.replace("abc", empty);
    REQUIRE(removal);
    CHECK(*removal == "ac");
  }
}

TEST_CASE("issue #54: detail::to_pcre2_sptr substitutes empty literal for null data", "[issue54][detail]") {
  auto const null_sv = std::string_view{};
  REQUIRE(null_sv.data() == nullptr);
  auto const* const ptr = pcrepp::detail::to_pcre2_sptr(null_sv);
  REQUIRE(ptr != nullptr);
  CHECK(ptr[0] == '\0');

  auto const non_null_sv = std::string_view{"abc"};
  CHECK(pcrepp::detail::to_pcre2_sptr(non_null_sv) == reinterpret_cast<PCRE2_SPTR8>(non_null_sv.data()));

  auto const empty_literal = std::string_view{""};
  REQUIRE(empty_literal.data() != nullptr);
  CHECK(pcrepp::detail::to_pcre2_sptr(empty_literal) == reinterpret_cast<PCRE2_SPTR8>(empty_literal.data()));
}
