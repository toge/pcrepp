#include "pcrepp.hpp"
#include <catch2/catch_test_macros.hpp>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

TEST_CASE("issue #57: lookup_named_capture rejects overlong names without allocation", "[issue57][named_capture]") {
  static_assert(noexcept(pcrepp::detail::lookup_named_capture(nullptr, std::string_view{})));
  static_assert(noexcept(std::declval<pcrepp::context<> const&>().capture_index(std::string_view{})));
  static_assert(noexcept(std::declval<pcrepp::match_result const&>().get(std::string_view{})));
  static_assert(noexcept(std::declval<pcrepp::match_result const&>().get<int>(std::string_view{})));
  static_assert(noexcept(std::declval<pcrepp::match_result const&>().try_get<int>(std::string_view{})));
  static_assert(noexcept(std::declval<pcrepp::match_result const&>()[std::string_view{}]));

  auto const ctx = pcrepp::context<>::create(R"((?<a>x))").value();
  auto const mr  = ctx.find("x");
  REQUIRE(mr);
  REQUIRE(*mr);

  // スタックバッファ上限ちょうど (255) / 超過 (256) / 空
  auto const max_name = std::string(255uz, 'a');
  CHECK(pcrepp::detail::lookup_named_capture(ctx.get_code(), max_name) == PCRE2_ERROR_NOSUBSTRING);
  CHECK(pcrepp::detail::lookup_named_capture(nullptr, std::string_view{"a"}) == PCRE2_ERROR_NOSUBSTRING);
  CHECK(pcrepp::detail::lookup_named_capture(ctx.get_code(), std::string_view{}) == PCRE2_ERROR_NOSUBSTRING);

  auto const long_name = std::string(256uz, 'a');
  CHECK(pcrepp::detail::lookup_named_capture(ctx.get_code(), long_name) == PCRE2_ERROR_NOSUBSTRING);
  CHECK(ctx.capture_index(long_name) == PCRE2_ERROR_NOSUBSTRING);
  CHECK(mr->try_get<std::string_view>(long_name) == std::nullopt);
  CHECK_FALSE(mr->try_get<int>(long_name).has_value());
  CHECK(mr->get(long_name).empty());
  CHECK((*mr)[long_name].empty());

  CHECK(ctx.capture_index("a") == 1);
}

TEST_CASE("issue #57: lookup_named_capture rejects names containing NUL", "[issue57][named_capture]") {
  auto const ctx = pcrepp::context<>::create(R"((?<a>x))").value();
  auto const mr  = ctx.find("x");
  REQUIRE(mr);
  REQUIRE(*mr);

  for (auto const nul_name : {std::string_view{"a\0b", 3uz}, std::string_view{"\0a", 2uz}, std::string_view{"a\0", 2uz}}) {
    CHECK(pcrepp::detail::lookup_named_capture(ctx.get_code(), nul_name) == PCRE2_ERROR_NOSUBSTRING);
    CHECK(ctx.capture_index(nul_name) == PCRE2_ERROR_NOSUBSTRING);
    CHECK_FALSE(mr->try_get<std::string_view>(nul_name).has_value());
    CHECK(mr->get(nul_name).empty());
    CHECK((*mr)[nul_name].empty());
  }
  CHECK(ctx.capture_index(std::string_view{"a", 1uz}) == 1);
}
