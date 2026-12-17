#include "catch2/catch_all.hpp"
#include "pcrepp.hpp"
#include <vector>
#include <string_view>

TEST_CASE("Zero-width matches", "[zero_width]") {
    using namespace std::string_view_literals;

    SECTION("find_all with a*") {
        auto ctx_res = pcrepp::context<>::create(R"(a*)");
        REQUIRE(ctx_res.has_value());
        auto const& ctx = *ctx_res;

        auto const target = "baac"sv;
        auto results = ctx.find_all(target);
        std::vector<std::string_view> matches;
        for (auto const& mr : results) {
            matches.push_back(mr[0]);
        }

        // b (pos 0): match ""
        // aa (pos 1): match "aa"
        // c (pos 3): match ""
        // end (pos 4): match ""
        REQUIRE(matches.size() == 4);
        CHECK(matches[0] == "");
        CHECK(matches[1] == "aa");
        CHECK(matches[2] == "");
        CHECK(matches[3] == "");
    }

    SECTION("find_all with (.*)") {
        auto ctx_res = pcrepp::context<>::create(R"((.*))");
        REQUIRE(ctx_res.has_value());
        auto const& ctx = *ctx_res;

        auto const target = "abc"sv;
        auto results = ctx.find_all(target);
        std::vector<std::string_view> matches;
        for (auto const& mr : results) {
            matches.push_back(mr[0]);
        }

        // abc (pos 0): match "abc"
        // end (pos 3): match ""
        REQUIRE(matches.size() == 2);
        CHECK(matches[0] == "abc");
        CHECK(matches[1] == "");
    }

    SECTION("split with zero-width match") {
        auto ctx_res = pcrepp::context<>::create(R"()"); // empty pattern matches everywhere
        REQUIRE(ctx_res.has_value());
        auto const& ctx = *ctx_res;

        auto const target = "abc"sv;
        auto parts = ctx.split(target);
        REQUIRE(parts.has_value());
        auto const& split_parts = *parts;

        // Expected behavior for zero-width split:
        // Match at 0: ""
        // Match at 1: "a"
        // Match at 2: "b"
        // Match at 3: "c"
        // After loop: ""
        REQUIRE(split_parts.size() == 5);
        CHECK(split_parts[0] == "");
        CHECK(split_parts[1] == "a");
        CHECK(split_parts[2] == "b");
        CHECK(split_parts[3] == "c");
        CHECK(split_parts[4] == "");
    }

    SECTION("zero-length capture groups") {
        {
            auto ctx_res = pcrepp::context<>::create(R"(a(.*)b)");
            REQUIRE(ctx_res.has_value());
            auto const& ctx = *ctx_res;

            auto const target = "ab"sv;
            auto results = ctx.find_all(target);
            auto it = results.begin();

            REQUIRE(it != results.end());
            auto const& mr = *it;
            CHECK(mr[0] == "ab");
            CHECK(mr[1] == "");
            CHECK(mr[1].empty());
        }
        {
            auto ctx_res = pcrepp::context<>::create(R"(^(.*)a)");
            REQUIRE(ctx_res.has_value());
            auto const& ctx = *ctx_res;

            auto const target = "a"sv;
            auto results = ctx.find_all(target);
            auto it = results.begin();

            REQUIRE(it != results.end());
            auto const& mr = *it;
            CHECK(mr[0] == "a");
            CHECK(mr[1] == "");
        }
        {
            auto ctx_res = pcrepp::context<>::create(R"(a(.*)$)");
            REQUIRE(ctx_res.has_value());
            auto const& ctx = *ctx_res;

            auto const target = "a"sv;
            auto results = ctx.find_all(target);
            auto it = results.begin();

            REQUIRE(it != results.end());
            auto const& mr = *it;
            CHECK(mr[0] == "a");
            CHECK(mr[1] == "");
        }
    }

    SECTION("split with capture groups (0-length)") {
        auto ctx_res = pcrepp::context<>::create(R"((,))");
        REQUIRE(ctx_res.has_value());
        auto const& ctx = *ctx_res;

        auto const target = "a,b"sv;
        auto parts = ctx.split(target);
        REQUIRE(parts.has_value());
        auto const& split_parts = *parts;

        REQUIRE(split_parts.size() == 2);
        CHECK(split_parts[0] == "a");
        CHECK(split_parts[1] == "b");
    }

    SECTION("UTF-8 zero-width iteration advances by codepoint boundaries") {
        auto ctx_res = pcrepp::context<>::create(R"((?=))", PCRE2_UTF);
        REQUIRE(ctx_res.has_value());
        auto const& ctx = *ctx_res;

        auto const target = "あいう"sv; // 3 codepoints, 9 bytes
        auto results = ctx.find_all(target);
        std::vector<size_t> starts;
        for (auto const& mr : results) {
            starts.push_back(mr.start_pos());
        }
        REQUIRE(results.error().empty());
        CHECK(starts == std::vector<size_t>({0uz, 3uz, 6uz, 9uz}));
    }

    SECTION("UTF-8 empty pattern split keeps codepoints intact") {
        auto ctx_res = pcrepp::context<>::create(R"()", PCRE2_UTF);
        REQUIRE(ctx_res.has_value());
        auto const& ctx = *ctx_res;

        auto const target = "あい"sv;
        auto parts = ctx.split(target);
        REQUIRE(parts.has_value());
        REQUIRE(parts->size() == 4);
        CHECK((*parts)[0] == "");
        CHECK((*parts)[1] == "あ");
        CHECK((*parts)[2] == "い");
        CHECK((*parts)[3] == "");
    }

    SECTION("UTF-8 zero-width callback replace advances by codepoint boundaries") {
        auto ctx_res = pcrepp::context<>::create(R"((?=))", PCRE2_UTF);
        REQUIRE(ctx_res.has_value());
        auto const& ctx = *ctx_res;

        auto replaced = ctx.replace("あいう"sv, [](pcrepp::match_result const&) -> std::string {
            return "|";
        });
        REQUIRE(replaced.has_value());
        CHECK(*replaced == "|あ|い|う|");
    }

    SECTION("UTF-8 a* zero-width iteration does not split codepoints") {
        auto ctx_res = pcrepp::context<>::create(R"(a*)", PCRE2_UTF);
        REQUIRE(ctx_res.has_value());
        auto const& ctx = *ctx_res;

        auto const target = "あaい"sv; // bytes: 3 + 1 + 3
        auto results = ctx.find_all(target);
        std::vector<size_t> starts;
        std::vector<std::string_view> values;
        for (auto const& mr : results) {
            starts.push_back(mr.start_pos());
            values.push_back(mr[0]);
            if (starts.size() > 10) {
                break;
            }
        }
        REQUIRE(results.error().empty());
        CHECK(starts == std::vector<size_t>({0uz, 3uz, 4uz, 7uz}));
        CHECK(values == std::vector<std::string_view>({"", "a", "", ""}));
    }

    SECTION("UTF-8 zero-width works with non-JIT context too") {
        auto ctx_res = pcrepp::context<false>::create(R"((?=))", PCRE2_UTF);
        REQUIRE(ctx_res.has_value());
        auto const& ctx = *ctx_res;

        auto const target = "あい"sv;
        auto results = ctx.find_all(target);
        std::vector<size_t> starts;
        for (auto const& mr : results) {
            starts.push_back(mr.start_pos());
        }
        REQUIRE(results.error().empty());
        CHECK(starts == std::vector<size_t>({0uz, 3uz, 6uz}));
    }

    SECTION("UTF-8 NTTP fast replace advances by codepoint boundaries") {
        // パターンに非ASCIIを含めることで auto_utf_options が PCRE2_UTF を付与する
        auto replaced = pcrepp::replace<R"((?=あ?))", R"(|)">("あいう"sv);
        REQUIRE(replaced.has_value());
        CHECK(*replaced == "|あ|い|う|");
    }

    SECTION("lookahead finds no duplicate zero-width matches at non-start positions") {
        auto ctx_res = pcrepp::context<>::create(R"((?=a))");
        REQUIRE(ctx_res.has_value());
        auto const& ctx = *ctx_res;

        // Target has 'a' at pos 1. (?=a) matches zero-width at pos 1 only.
        // Should NOT emit duplicate at pos 1, and should not match at pos 0 or 2.
        auto const target = "xab"sv;
        auto results = ctx.find_all(target);
        std::vector<std::pair<size_t, size_t>> positions;
        for (auto const& mr : results) {
            positions.emplace_back(mr.start_pos(), mr.end_pos());
        }

        REQUIRE(positions.size() == 1);
        CHECK(positions[0] == std::pair{1uz, 1uz});
    }

    SECTION("lookbehind finds no duplicate zero-width matches at non-start positions") {
        auto ctx_res = pcrepp::context<>::create(R"((?<=a))");
        REQUIRE(ctx_res.has_value());
        auto const& ctx = *ctx_res;

        // 'a' at pos 1. (?<=a) matches zero-width at pos 2 only.
        auto const target = "xab"sv;
        auto results = ctx.find_all(target);
        std::vector<std::pair<size_t, size_t>> positions;
        for (auto const& mr : results) {
            positions.emplace_back(mr.start_pos(), mr.end_pos());
        }

        REQUIRE(positions.size() == 1);
        CHECK(positions[0] == std::pair{2uz, 2uz});
    }

    SECTION("zero-width match at start position does not duplicate") {
        // a* on target where 'a' does not start: zero-width at pos 0 only.
        auto ctx_res = pcrepp::context<>::create(R"(a*)");
        REQUIRE(ctx_res.has_value());
        auto const& ctx = *ctx_res;

        auto const target = "baac"sv;
        auto results = ctx.find_all(target);
        std::vector<std::pair<size_t, size_t>> positions;
        for (auto const& mr : results) {
            positions.emplace_back(mr.start_pos(), mr.end_pos());
        }

        // Expected: "" at 0, "aa" at 1-3, "" at 3, "" at 4
        REQUIRE(positions.size() == 4);
        CHECK(positions[0] == std::pair{0uz, 0uz});
        CHECK(positions[1] == std::pair{1uz, 3uz});
        CHECK(positions[2] == std::pair{3uz, 3uz});
        CHECK(positions[3] == std::pair{4uz, 4uz});
    }
}
