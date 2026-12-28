#include "pcrepp.hpp"
#include <catch2/catch_test_macros.hpp>
#include <string>

TEST_CASE("issue #66: clear_limits releases runtime limits and allows JIT again", "[issue66][limits]") {
  SECTION("depth_limit is cleared") {
    auto       ctx   = pcrepp::context<true>::create("(*NO_START_OPT)(a+)+b").value();
    auto const input = std::string(20uz, 'a') + 'c';

    ctx.set_depth_limit(10u);
    auto const limited = ctx.replace(input, "R");
    REQUIRE_FALSE(limited.has_value());
    CHECK(limited.error().find("code " + std::to_string(PCRE2_ERROR_DEPTHLIMIT)) != std::string::npos);

    ctx.clear_limits();
    auto const cleared = ctx.replace(input, "R");
    REQUIRE(cleared.has_value());
    CHECK(*cleared == input);
  }

  SECTION("match_limit is cleared") {
    auto       ctx   = pcrepp::context<true>::create(R"(z|(x+x+)+y)").value();
    auto const input = "z " + std::string(12uz, 'x');

    ctx.set_match_limit(10u);
    auto const limited = ctx.replace(input, "R");
    REQUIRE_FALSE(limited.has_value());
    CHECK(limited.error().find("code " + std::to_string(PCRE2_ERROR_MATCHLIMIT)) != std::string::npos);

    ctx.clear_limits();
    auto const cleared = ctx.replace(input, "R");
    REQUIRE(cleared.has_value());
    CHECK(*cleared == "R " + std::string(12uz, 'x'));
  }

  SECTION("heap_limit is cleared") {
    auto       ctx   = pcrepp::context<false>::create(R"(a(?R)?a)").value();
    auto const input = std::string(2000uz, 'a');

    ctx.set_heap_limit(20u);
    auto const limited = ctx.replace(input, "R");
    REQUIRE_FALSE(limited.has_value());
    CHECK(limited.error().find("code " + std::to_string(PCRE2_ERROR_HEAPLIMIT)) != std::string::npos);

    ctx.clear_limits();
    auto const cleared = ctx.replace(input, "R");
    REQUIRE(cleared.has_value());
    CHECK(*cleared == "R");
  }

  SECTION("offset_limit is cleared") {
    auto ctx = pcrepp::context<true>::create(R"(\d+)", PCRE2_USE_OFFSET_LIMIT).value();

    ctx.set_offset_limit(3uz);
    auto const limited = ctx.find("abc 123");
    REQUIRE(limited.has_value());
    CHECK_FALSE(static_cast<bool>(*limited));

    ctx.clear_limits();
    auto const cleared = ctx.find("abc 123");
    REQUIRE(cleared.has_value());
    REQUIRE(static_cast<bool>(*cleared));
    CHECK((*cleared).get(0uz) == "123");
  }

  SECTION("inline pattern limits are not removed") {
    auto       ctx   = pcrepp::context<true>::create("(*NO_START_OPT)(*LIMIT_DEPTH=10)(a+)+b").value();
    auto const input = std::string(20uz, 'a') + 'c';

    ctx.clear_limits();
    auto const result = ctx.replace(input, "R");
    REQUIRE_FALSE(result.has_value());
    CHECK(result.error().find("code " + std::to_string(PCRE2_ERROR_DEPTHLIMIT)) != std::string::npos);
  }
}
