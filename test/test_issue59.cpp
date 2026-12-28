#define PCRE2_CODE_UNIT_WIDTH 8
#include "pcrepp.hpp"
#include <catch2/catch_test_macros.hpp>
#include <pcre2.h>

TEST_CASE("issue #59: pre-defined PCRE2_CODE_UNIT_WIDTH 8 is accepted", "[issue59][macro]") {
  auto const ctx = pcrepp::context<>::create("a").value();
  auto const r   = ctx.find("a");
  REQUIRE(r);
  CHECK(static_cast<bool>(*r));
}
