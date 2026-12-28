#include "pcrepp.hpp"
#include <catch2/catch_test_macros.hpp>

TEST_CASE("issue #52: detail::valid_match_offsets rejects malformed match offsets", "[issue52][offsets]") {
  using pcrepp::detail::valid_match_offsets;

  CHECK(valid_match_offsets(0uz, 0uz, 3uz, 3uz));
  CHECK(valid_match_offsets(1uz, 1uz, 1uz, 3uz));
  CHECK_FALSE(valid_match_offsets(1uz, 0uz, 2uz, 3uz));  // append_pos > start
  CHECK_FALSE(valid_match_offsets(0uz, 2uz, 1uz, 3uz));  // start > end
  CHECK_FALSE(valid_match_offsets(0uz, 0uz, 4uz, 3uz));  // end > target
  CHECK_FALSE(valid_match_offsets(0uz, PCRE2_UNSET, 1uz, 3uz));
  CHECK_FALSE(valid_match_offsets(0uz, 0uz, PCRE2_UNSET, 3uz));
}
