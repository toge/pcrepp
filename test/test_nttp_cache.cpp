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
