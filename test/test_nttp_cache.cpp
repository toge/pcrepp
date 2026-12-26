#include <catch2/catch_test_macros.hpp>
#include "pcrepp.hpp"
#include <iostream>
#include <vector>

TEST_CASE("NTTP find_all caching and compile API", "[nttp]") {
    using namespace pcrepp;
    std::cout << "Starting NTTP find_all caching test" << std::endl;

    SECTION("Direct find_all call") {
        auto results_res = find_all<"abc">("abc abc abc");
        REQUIRE(results_res.has_value());
        int count = 0;
        for (auto const& mr : *results_res) {
            CHECK(mr.get(0) == "abc");
            count++;
        }
        CHECK(count == 3);
    }

    SECTION("Using compile and nttp_regex object") {
        static constexpr auto re = compile<"(\\w+)">();
        auto target = std::string_view{"hello world"};
        auto results_res = re.find_all(target);

        REQUIRE(results_res.has_value());
        REQUIRE(std::ranges::distance(*results_res) == 2);

        auto it = results_res->begin();
        auto r1 = *it;
        CHECK(r1.get(0) == "hello");
        CHECK(r1.get(1) == "hello");
    }

    SECTION("Using literal operator _re") {
        auto re = "(\\d+)"_re;
        auto results_res = re.find_all("123 456");
        REQUIRE(results_res.has_value());
        REQUIRE(std::ranges::distance(*results_res) == 2);
        auto it = results_res->begin();
        auto r1 = *it;
        CHECK(r1.get(0) == "123");
        CHECK(r1.get(1) == "123");
    }
}

TEST_CASE("error-returning NTTP APIs are not noexcept", "[nttp][noexcept]") {
  using namespace pcrepp;
  auto const target = std::string_view{"a"};
  auto const re     = nttp_regex<"a">{};
  auto const res    = nttp_match_result<"a">{};
  static_assert(not noexcept(detail::try_get_nttp_context<"a">()));
  static_assert(not noexcept(detail::get_nttp_context<"a">()));
  static_assert(not noexcept(compile_utf<"a">()));
  static_assert(not noexcept(context_create_utf(target)));
  static_assert(not noexcept(context_create_utf<true, PCRE2_JIT_COMPLETE>(target)));
  static_assert(not noexcept(re.find(target)));
  static_assert(not noexcept(re.find_all(target)));
  static_assert(not noexcept(res.get<"a">()));
  SUCCEED();
}

TEST_CASE("NTTP context cache supports JITFlags", "[nttp][cache]") {
  using namespace pcrepp;
  auto const default_res  = detail::try_get_nttp_context<R"((\w+))">();
  auto const explicit_res = detail::try_get_nttp_context<R"((\w+))", true, PCRE2_JIT_COMPLETE>();
  REQUIRE(default_res.has_value());
  REQUIRE(explicit_res.has_value());
  CHECK(*default_res == *explicit_res);

  constexpr auto partial_flags = PCRE2_JIT_PARTIAL_SOFT;
  auto const     partial_res   = detail::try_get_nttp_context<R"((\w+))", true, partial_flags>();
  static_assert(std::same_as<std::remove_cvref_t<decltype(*partial_res)>, context<true, partial_flags> const*>);
  REQUIRE(partial_res.has_value());
  CHECK((*partial_res)->get_code() != (*default_res)->get_code());

  constexpr auto flags_no_jit = PCRE2_JIT_COMPLETE | PCRE2_JIT_PARTIAL_HARD;
  auto const     no_jit_res   = detail::get_nttp_context<R"((\w+))", false, flags_no_jit>();
  static_assert(std::same_as<std::remove_cvref_t<decltype(*no_jit_res)>, context<false, flags_no_jit> const*>);
  REQUIRE(no_jit_res.has_value());
  SUCCEED();
}
