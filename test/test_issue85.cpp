#include "pcrepp.hpp"
#include <catch2/catch_test_macros.hpp>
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

  auto ctx = pcrepp::context<>::create("a").value();
  ctx.set_depth_limit(10u);
  auto const failed = ctx.find("a");
  REQUIRE_FALSE(failed.has_value());
  CHECK(failed.error().find("Match context") != std::string::npos);
  CHECK(g_factory_calls == 1);

  ctx.clear_limits();

  // clear_limits 後は再び生成を試みる (ラッチが残っていれば factory は呼ばれない)
  g_fail_alloc = false;
  ctx.set_depth_limit(100u);
  CHECK(g_factory_calls == 2);

  auto const recovered = ctx.find("a");
  REQUIRE(recovered.has_value());
  CHECK(static_cast<bool>(*recovered));
}

TEST_CASE("issue #85: compile resets match context allocation failure latch", "[issue85][limits]") {
  auto const scope = factory_scope{&controllable_factory};
  g_factory_calls  = 0;
  g_fail_alloc     = true;

  auto ctx = pcrepp::context<>::create("a").value();
  ctx.set_depth_limit(10u);
  REQUIRE_FALSE(ctx.find("a").has_value());
  CHECK(g_factory_calls == 1);

  g_fail_alloc = false;
  REQUIRE(ctx.compile("a"));

  auto const recovered = ctx.find("a");
  REQUIRE(recovered.has_value());
  CHECK(static_cast<bool>(*recovered));
}
