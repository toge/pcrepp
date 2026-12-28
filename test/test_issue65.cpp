#include "pcrepp.hpp"
#include <catch2/catch_test_macros.hpp>
#include <utility>

namespace {
auto fail_jit_nomem(pcre2_code*, uint32_t) noexcept -> int {
  return PCRE2_ERROR_NOMEMORY;
}
auto fail_jit_unsupported(pcre2_code*, uint32_t) noexcept -> int {
  return PCRE2_ERROR_JIT_UNSUPPORTED;
}

struct jit_scope {
  pcrepp::detail::jit_compile_fn prev;
  explicit jit_scope(pcrepp::detail::jit_compile_fn const fn) noexcept : prev(std::exchange(pcrepp::detail::jit_compile_factory, fn)) {}
  ~jit_scope() { pcrepp::detail::jit_compile_factory = prev; }
  jit_scope(jit_scope const&)                    = delete;
  auto operator=(jit_scope const&) -> jit_scope& = delete;
};
}  // namespace

TEST_CASE("issue #65: JIT compile failure falls back to interpreter", "[issue65][jit]") {
  SECTION("NOMEMORY (W^X / SELinux etc)") {
    auto const scope = jit_scope{&fail_jit_nomem};
    auto const res   = pcrepp::context<true>::create("(a)");
    REQUIRE(res.has_value());
    CHECK(res->jit_size() == 0uz);
    auto const m = res->find("a");
    REQUIRE(m.has_value());
    CHECK(static_cast<bool>(*m));
  }

  SECTION("JIT_UNSUPPORTED") {
    auto const scope = jit_scope{&fail_jit_unsupported};
    auto const res   = pcrepp::context<true>::create("(a)");
    REQUIRE(res.has_value());
    CHECK(res->jit_size() == 0uz);
    auto const m = res->find("a");
    REQUIRE(m.has_value());
    CHECK(static_cast<bool>(*m));
  }

  SECTION("pattern constructor falls back without abort") {
    auto const scope = jit_scope{&fail_jit_nomem};
    auto const ctx   = pcrepp::context<true>{"(a)"};
    CHECK(ctx.jit_size() == 0uz);
    auto const m = ctx.find("a");
    REQUIRE(m.has_value());
    CHECK(static_cast<bool>(*m));
  }

  SECTION("NTTP find works with JIT fallback") {
    auto const scope = jit_scope{&fail_jit_nomem};
    auto const r     = pcrepp::find<"issue65(a)">("issue65a");
    REQUIRE(r);
    CHECK(r->matched);
    CHECK(r->get<1>() == "issue65a");
    CHECK(r->get<2>() == "a");

    auto const ctx_res = pcrepp::detail::try_get_nttp_context<"issue65(a)">();
    REQUIRE(ctx_res);
    CHECK((*ctx_res)->jit_size() == 0uz);
  }
}
