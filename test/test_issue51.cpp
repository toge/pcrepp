#include "pcrepp.hpp"
#include <catch2/catch_test_macros.hpp>
#include <string_view>

TEST_CASE("issue #51: context::find reports ovector overflow (rc == 0) as an error", "[issue51][find]") {
  auto const ctx   = pcrepp::context<>::create("(a)").value();
  auto const input = std::string_view{"a"};

  SECTION("raw match data with insufficient ovector") {
    auto* md = pcre2_match_data_create(1, nullptr);
    REQUIRE(md);
    auto const result = ctx.find(input, md);
    pcre2_match_data_free(md);

    REQUIRE_FALSE(result.has_value());
    CHECK(result.error().find("ovector") != std::string::npos);
  }

  SECTION("match_result with insufficient capacity") {
    pcrepp::match_result mr{ctx, 1uz};
    auto const           result = ctx.find(input, mr);

    REQUIRE_FALSE(result.has_value());
    CHECK(result.error().find("ovector") != std::string::npos);
    CHECK_FALSE(static_cast<bool>(mr));
  }

  SECTION("unmatched input still returns 0 with insufficient capacity") {
    pcrepp::match_result mr{ctx, 1uz};
    auto const           result = ctx.find("b", mr);

    REQUIRE(result.has_value());
    CHECK(*result == 0);
    CHECK_FALSE(static_cast<bool>(mr));
  }

  SECTION("match() reports insufficient capacity as an error") {
    pcrepp::match_result mr{ctx, 1uz};
    auto const           result = ctx.match(input, mr);

    REQUIRE_FALSE(result.has_value());
    CHECK(result.error().find("ovector") != std::string::npos);
  }

  SECTION("non-JIT context reports insufficient capacity") {
    auto const           nojit = pcrepp::context<false>::create("(a)").value();
    pcrepp::match_result mr{nojit, 1uz};
    auto const           result = nojit.find(input, mr);

    REQUIRE_FALSE(result.has_value());
    CHECK(result.error().find("ovector") != std::string::npos);
  }

  SECTION("error clears previous match state") {
    auto const           optional_ctx = pcrepp::context<>::create("(a)?").value();
    pcrepp::match_result mr{optional_ctx, 1uz};
    REQUIRE(optional_ctx.find("", mr));
    CHECK(static_cast<bool>(mr));

    auto const result = optional_ctx.find("a", mr);
    REQUIRE_FALSE(result.has_value());
    CHECK(result.error().find("ovector") != std::string::npos);
    CHECK_FALSE(static_cast<bool>(mr));
  }
}
