#include "pcrepp.hpp"
#include <catch2/catch_test_macros.hpp>
#include <string>
#include <utility>

namespace {
auto g_factory_calls = 0;
auto g_fail_alloc    = true;

auto controllable_factory() noexcept -> pcre2_match_context* {
  ++g_factory_calls;
  if (g_fail_alloc) {
    return nullptr;
  }
  return pcre2_match_context_create(nullptr);
}

struct factory_scope {
  pcrepp::detail::match_context_factory_fn prev;
  explicit factory_scope(pcrepp::detail::match_context_factory_fn const fn) noexcept : prev(pcrepp::detail::match_context_factory.load(std::memory_order_acquire)) {
    pcrepp::detail::match_context_factory.store(fn, std::memory_order_release);
  }
  ~factory_scope() { pcrepp::detail::match_context_factory.store(prev, std::memory_order_release); }
  factory_scope(factory_scope const&)                    = delete;
  auto operator=(factory_scope const&) -> factory_scope& = delete;
};
}  // namespace

TEST_CASE("issue #85: clear_limits resets match context allocation failure latch", "[issue85][limits]") {
  auto const scope = factory_scope{&controllable_factory};
  g_factory_calls  = 0;
  g_fail_alloc     = true;

  auto       ctx   = pcrepp::context<>::create("(*NO_START_OPT)(a+)+b").value();
  auto const input = std::string(20uz, 'a') + 'c';

  ctx.set_depth_limit(10u);
  auto const failed = ctx.find(input);
  REQUIRE_FALSE(failed.has_value());
  CHECK(failed.error().find("Match context") != std::string::npos);
  CHECK(g_factory_calls == 1);

  // clear_limits 直後は再設定なしでも通常マッチへ復帰できる
  ctx.clear_limits();
  auto const unlimited = ctx.find(input);
  REQUIRE(unlimited.has_value());
  CHECK_FALSE(static_cast<bool>(*unlimited));

  // 再設定時は factory が再試行され、設定した制限が実際に有効になる
  g_fail_alloc = false;
  ctx.set_depth_limit(10u);
  CHECK(g_factory_calls == 2);
  auto const limited = ctx.find(input);
  REQUIRE_FALSE(limited.has_value());
  CHECK(limited.error().find("code " + std::to_string(PCRE2_ERROR_DEPTHLIMIT)) != std::string::npos);
}

TEST_CASE("issue #85: continued OOM re-latches until clear_limits", "[issue85][limits]") {
  auto const scope = factory_scope{&controllable_factory};
  g_factory_calls  = 0;
  g_fail_alloc     = true;

  auto ctx = pcrepp::context<>::create("a").value();
  ctx.set_depth_limit(10u);
  REQUIRE_FALSE(ctx.find("a").has_value());
  CHECK(g_factory_calls == 1);

  ctx.clear_limits();
  ctx.set_depth_limit(10u);
  CHECK(g_factory_calls == 2);
  ctx.set_depth_limit(20u);
  CHECK(g_factory_calls == 2);

  auto const failed_find = ctx.find("a");
  REQUIRE_FALSE(failed_find.has_value());
  CHECK(failed_find.error().find("Match context") != std::string::npos);
  auto const failed_replace = ctx.replace("a", "b");
  REQUIRE_FALSE(failed_replace.has_value());
  CHECK(failed_replace.error().find("Match context") != std::string::npos);
}

TEST_CASE("issue #85: compile keeps failure latch fail-closed until clear_limits", "[issue85][limits]") {
  auto const scope = factory_scope{&controllable_factory};
  g_factory_calls  = 0;
  g_fail_alloc     = true;

  auto ctx = pcrepp::context<>{};
  ctx.set_depth_limit(10u);
  CHECK(g_factory_calls == 1);

  REQUIRE(ctx.compile("a"));
  auto const still_failed = ctx.find("a");
  REQUIRE_FALSE(still_failed.has_value());
  CHECK(still_failed.error().find("Match context") != std::string::npos);
  CHECK(g_factory_calls == 1);

  ctx.clear_limits();
  auto const recovered = ctx.find("a");
  REQUIRE(recovered.has_value());
  CHECK(static_cast<bool>(*recovered));
}

TEST_CASE("issue #85: moved context preserves failure latch and clear_limits recovers", "[issue85][limits]") {
  auto const scope = factory_scope{&controllable_factory};
  g_factory_calls  = 0;
  g_fail_alloc     = true;

  auto ctx = pcrepp::context<>::create("a").value();
  ctx.set_depth_limit(10u);
  auto moved = std::move(ctx);

  auto const still_failed = moved.find("a");
  REQUIRE_FALSE(still_failed.has_value());
  CHECK(still_failed.error().find("Match context") != std::string::npos);

  moved.clear_limits();
  auto const recovered = moved.find("a");
  REQUIRE(recovered.has_value());
  CHECK(static_cast<bool>(*recovered));
}
