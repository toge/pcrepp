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
    auto const         result = ctx.find(input, mr);

    REQUIRE_FALSE(result.has_value());
    CHECK(result.error().find("ovector") != std::string::npos);
    CHECK_FALSE(static_cast<bool>(mr));
  }
}
