#include "pcrepp.hpp"
#include <catch2/catch_test_macros.hpp>

namespace {
auto fail_jit_nomem(pcre2_code*, uint32_t) -> int {
  return PCRE2_ERROR_NOMEMORY;
}
auto fail_jit_unsupported(pcre2_code*, uint32_t) -> int {
  return PCRE2_ERROR_JIT_UNSUPPORTED;
}

struct jit_scope {
  explicit jit_scope(pcrepp::detail::jit_compile_fn fn) noexcept { pcrepp::detail::jit_compile_factory.store(fn, std::memory_order_release); }
  ~jit_scope() { pcrepp::detail::jit_compile_factory.store(nullptr, std::memory_order_release); }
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

  SECTION("default constructor falls back without abort") {
    auto const scope = jit_scope{&fail_jit_nomem};
    auto const ctx   = pcrepp::context<true>{"(a)"};
    CHECK(ctx.jit_size() == 0uz);
  }

  SECTION("invalid JIT flags fall back") {
    auto const res = pcrepp::context<true, 0u>::create("(a)");
    REQUIRE(res.has_value());
    CHECK(res->jit_size() == 0uz);
  }

  SECTION("NTTP find works with JIT fallback") {
    auto const scope = jit_scope{&fail_jit_nomem};
    auto const r     = pcrepp::find<"issue65(a)">("issue65a");
    REQUIRE(r);
    CHECK(r->matched);
    CHECK(r->get<1>() == "issue65a");
  }
}
