#include "pcrepp.hpp"
#include <catch2/catch_test_macros.hpp>
#include <string>
#include <string_view>
#include <vector>
#if !defined(__EMSCRIPTEN__) && !defined(__wasi__)
#include <thread>
#endif

TEST_CASE("issue #53: iterator keeps error state alive after temporary range is destroyed", "[issue53][iteration]") {
  auto ctx = pcrepp::context<>::create(R"(a|((b+)+c))").value();
  ctx.set_depth_limit(10u);
  auto const input = "a" + std::string(20uz, 'b') + 'x';

  auto it = ctx.find_all(input).begin();
  ++it;

  CHECK(it.error().find("code " + std::to_string(PCRE2_ERROR_DEPTHLIMIT)) != std::string_view::npos);
}

TEST_CASE("issue #53: concurrent iteration over a shared const match_range is safe", "[issue53][iteration]") {
#if !defined(__EMSCRIPTEN__) && !defined(__wasi__)
  auto ctx = pcrepp::context<>::create(R"(a|((b+)+c))").value();
  ctx.set_depth_limit(10u);
  auto const input = "a" + std::string(20uz, 'b') + 'x';
  auto const range = ctx.find_all(input);
  REQUIRE(range);

  constexpr auto thread_count = 8;
  auto           results      = std::vector<std::string>(thread_count);
  auto           threads      = std::vector<std::thread>{};
  threads.reserve(thread_count);
  for (auto i = 0; i < thread_count; ++i) {
    threads.emplace_back([&, i] {
      auto it = range.begin();
      ++it;
      results[static_cast<size_t>(i)] = std::string{it.error()};
      // 反復と並行して共有 range の読み取りパスを通す
      (void)static_cast<bool>(range);
      (void)range.error();
    });
  }
  for (auto& t : threads) {
    t.join();
  }

  CHECK_FALSE(static_cast<bool>(range));
  CHECK(range.error().find("code " + std::to_string(PCRE2_ERROR_DEPTHLIMIT)) != std::string::npos);
  for (auto const& result : results) {
    CHECK(result.find("code " + std::to_string(PCRE2_ERROR_DEPTHLIMIT)) != std::string::npos);
  }
#else
  // Emscripten / WASI: std::thread 未対応のためスキップ
  CHECK(true);
#endif
}
