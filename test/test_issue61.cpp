#include "pcrepp.hpp"
#include <catch2/catch_test_macros.hpp>
#include <string>
#include <utility>

namespace {
int  g_factory_calls = 0;
auto failing_factory() noexcept -> pcre2_match_context* {
  ++g_factory_calls;
  return nullptr;
}

struct factory_scope {
  explicit factory_scope(pcrepp::detail::match_context_factory_fn fn) noexcept { pcrepp::detail::match_context_factory.store(fn, std::memory_order_release); }
  ~factory_scope() { pcrepp::detail::match_context_factory.store(nullptr, std::memory_order_release); }
};
}  // namespace

TEST_CASE("issue #61: match context OOM fails closed for all match entry points", "[issue61][limits]") {
  g_factory_calls  = 0;
  auto const scope = factory_scope{&failing_factory};
  auto       ctx   = pcrepp::context<>::create("a").value();

  // 連鎖 setter がクラッシュせず、失敗がラッチされる (2 回目以降は生成を再試行しない)
  ctx.set_match_limit(10u).set_depth_limit(10u).set_heap_limit(10u).set_offset_limit(10u);
  CHECK(g_factory_calls == 1);

  auto const f = ctx.find("a");
  REQUIRE_FALSE(f.has_value());
  CHECK(f.error().find("Match context") != std::string::npos);

  auto const r = ctx.replace("a", "b");
  REQUIRE_FALSE(r.has_value());
  CHECK(r.error().find("Match context") != std::string::npos);

  auto const m = ctx.match("a");
  REQUIRE_FALSE(m.has_value());
  CHECK(m.error().find("Match context") != std::string::npos);

  auto const fa = ctx.find_all("a");
  CHECK_FALSE(static_cast<bool>(fa));
  CHECK(fa.error().find("Match context") != std::string::npos);

  auto const sp = ctx.split("a");
  REQUIRE_FALSE(sp.has_value());
  CHECK(sp.error().find("Match context") != std::string::npos);

  auto const cb = ctx.replace("a", [](pcrepp::match_result const&) -> std::string { return "b"; });
  REQUIRE_FALSE(cb.has_value());
  CHECK(cb.error().find("Match context") != std::string::npos);
}

TEST_CASE("issue #61: match context failure latch survives move", "[issue61][limits]") {
  auto const scope = factory_scope{&failing_factory};

  auto ctx = pcrepp::context<>::create("a").value();
  ctx.set_depth_limit(10u);
  auto const moved = std::move(ctx);
  auto const f     = moved.find("a");
  REQUIRE_FALSE(f.has_value());
  CHECK(f.error().find("Match context") != std::string::npos);
}

TEST_CASE("issue #61: without failure hook limits work normally", "[issue61][limits]") {
  auto ctx = pcrepp::context<>::create("a").value();
  ctx.set_match_limit(1000u);
  auto const f = ctx.find("a");
  REQUIRE(f.has_value());
  CHECK(static_cast<bool>(*f));
}
