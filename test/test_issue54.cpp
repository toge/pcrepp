#include "pcrepp.hpp"
#include <catch2/catch_test_macros.hpp>
#include <string>
#include <string_view>

TEST_CASE("issue #54: default-constructed string_view is accepted by PCRE2 APIs", "[issue54][null]") {
  auto const empty = std::string_view{};
  REQUIRE(empty.data() == nullptr);

  SECTION("compile empty pattern") {
    auto ctx = pcrepp::context<>::create(empty);
    REQUIRE(ctx);
    auto const result = ctx->find(std::string_view{});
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
}
