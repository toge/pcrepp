#include "pcrepp.hpp"
#include <catch2/catch_test_macros.hpp>
#include <string>
#include <type_traits>
#include <utility>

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
    auto       ctx   = pcrepp::context<true>::create(R"(a(?R)?a)").value();
    auto const input = std::string(200uz, 'a');

    ctx.set_heap_limit(20u);
    auto const limited = ctx.find(input);
    REQUIRE_FALSE(limited.has_value());
    CHECK(limited.error().find("code " + std::to_string(PCRE2_ERROR_HEAPLIMIT)) != std::string::npos);

    ctx.clear_limits();
    auto const cleared = ctx.find(input);
    REQUIRE(cleared.has_value());
    REQUIRE(static_cast<bool>(*cleared));
    CHECK((*cleared).get(0uz) == input);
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

  SECTION("JIT execution resumes after clear_limits") {
    auto jit_available = 0;
    pcre2_config(PCRE2_CONFIG_JIT, &jit_available);
    auto       ctx   = pcrepp::context<true>::create(R"(a(?R)?a)").value();
    auto const input = std::string(2000uz, 'a');

    if (jit_available == 0 || ctx.jit_size() == 0uz) {
      SUCCEED();
    } else {
      auto const initial = ctx.find(input);
      REQUIRE_FALSE(initial.has_value());
      CHECK(initial.error().find("code " + std::to_string(PCRE2_ERROR_JIT_STACKLIMIT)) != std::string::npos);

      // 緩い depth_limit を設定すると PCRE2_NO_JIT でインタプリタ実行になり成功する
      ctx.set_depth_limit(100000u);
      auto const interpreter = ctx.find(input);
      REQUIRE(interpreter.has_value());
      CHECK(static_cast<bool>(*interpreter));

      // 解除後は JIT に復帰するため再び JIT スタック上限に達する
      ctx.clear_limits();
      auto const restored = ctx.find(input);
      REQUIRE_FALSE(restored.has_value());
      CHECK(restored.error().find("code " + std::to_string(PCRE2_ERROR_JIT_STACKLIMIT)) != std::string::npos);
    }
  }

  SECTION("inline pattern limits are not removed") {
    auto       depth_ctx   = pcrepp::context<true>::create("(*NO_START_OPT)(*LIMIT_DEPTH=10)(a+)+b", PCRE2_USE_OFFSET_LIMIT).value();
    auto const depth_input = std::string(20uz, 'a') + 'c';
    depth_ctx.set_match_limit(100000u).set_heap_limit(100000u).set_offset_limit(3uz);
    depth_ctx.clear_limits();
    auto const depth_result = depth_ctx.replace(depth_input, "R");
    REQUIRE_FALSE(depth_result.has_value());
    CHECK(depth_result.error().find("code " + std::to_string(PCRE2_ERROR_DEPTHLIMIT)) != std::string::npos);

    auto       heap_ctx   = pcrepp::context<true>::create("(*LIMIT_HEAP=20)a(?R)?a", PCRE2_USE_OFFSET_LIMIT).value();
    auto const heap_input = std::string(2000uz, 'a');
    heap_ctx.set_match_limit(100000u).set_depth_limit(100000u).set_offset_limit(3uz);
    heap_ctx.clear_limits();
    auto const heap_result = heap_ctx.find(heap_input);
    REQUIRE_FALSE(heap_result.has_value());
    CHECK(heap_result.error().find("code " + std::to_string(PCRE2_ERROR_HEAPLIMIT)) != std::string::npos);
  }

  SECTION("all runtime limits are cleared together") {
    auto ctx = pcrepp::context<true>::create(R"(\d+)", PCRE2_USE_OFFSET_LIMIT).value();
    ctx.set_match_limit(100000u).set_depth_limit(100000u).set_heap_limit(100000u).set_offset_limit(3uz);

    auto const limited = ctx.find("abc 123");
    REQUIRE(limited.has_value());
    CHECK_FALSE(static_cast<bool>(*limited));

    ctx.clear_limits();
    auto const cleared = ctx.find("abc 123");
    REQUIRE(cleared.has_value());
    REQUIRE(static_cast<bool>(*cleared));
    CHECK((*cleared).get(0uz) == "123");
  }

  SECTION("limits can be applied again after clear_limits") {
    auto       ctx   = pcrepp::context<true>::create("(*NO_START_OPT)(a+)+b").value();
    auto const input = std::string(20uz, 'a') + 'c';

    ctx.set_depth_limit(10u);
    auto const first = ctx.find(input);
    REQUIRE_FALSE(first.has_value());
    CHECK(first.error().find("code " + std::to_string(PCRE2_ERROR_DEPTHLIMIT)) != std::string::npos);

    ctx.clear_limits();
    ctx.set_depth_limit(10u);
    auto const second = ctx.find(input);
    REQUIRE_FALSE(second.has_value());
    CHECK(second.error().find("code " + std::to_string(PCRE2_ERROR_DEPTHLIMIT)) != std::string::npos);

    ctx.clear_limits();
    auto const cleared = ctx.find(input);
    REQUIRE(cleared.has_value());
    CHECK_FALSE(static_cast<bool>(*cleared));
  }

  SECTION("clear_limits contract") {
    static_assert(noexcept(std::declval<pcrepp::context<>&>().clear_limits()));
    static_assert(std::is_same_v<decltype(std::declval<pcrepp::context<>&>().clear_limits()), pcrepp::context<>&>);

    auto empty = pcrepp::context<>{};
    CHECK(&empty.clear_limits() == &empty);
    empty.clear_limits();

    auto ctx = pcrepp::context<>::create(R"(a)").value();
    CHECK(&ctx.clear_limits() == &ctx);
    ctx.clear_limits();

    auto moved = std::move(ctx);
    CHECK(&moved.clear_limits() == &moved);
    moved.clear_limits();
  }
}
