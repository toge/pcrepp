#include "pcrepp.hpp"
#include <catch2/catch_test_macros.hpp>

TEST_CASE("constexpr capture group counting", "[capture_count]") {
  using pcrepp::detail::count_capture_groups;

  static_assert(count_capture_groups(R"()") == 0);
  static_assert(count_capture_groups(R"((a))") == 1);
  static_assert(count_capture_groups(R"((a)(b)(c))") == 3);
  static_assert(count_capture_groups(R"((?:a)(b)(?:c))") == 1);
  static_assert(count_capture_groups(R"((?=a)(?!b)(?<=c)(?<!d))") == 0);
  static_assert(count_capture_groups(R"((?<name>a)(?'id'b)(?P<x>c))") == 3);
  static_assert(count_capture_groups(R"(\((a)\)[(][)]([)])") == 2);
  static_assert(count_capture_groups(R"((?#comment)(a)(?>x)(b))") == 2);
  static_assert(count_capture_groups(R"([]](a))") == 1);
  static_assert(count_capture_groups(R"([^]](a))") == 1);
  static_assert(count_capture_groups(R"([()])") == 0);
  static_assert(count_capture_groups(R"re(<li class=\"item-card[\\s\\S]*?data-product-id=\"([0-9]+)\"[\\s\\S]*?data-product-price=\"([0-9]+)\"[\\s\\S]*?<div class=\"item-card__title\"><a[\\s\\S]*?href=\"(https://booth\\.pm/ja/items/[0-9]+)\">([\\s\\S]*?)</a>[\\s\\S]*?<div class=\"item-card__shop-name\">([\\s\\S]*?)</div>\000")re") == 5);
  CHECK(count_capture_groups(R"((a)(b))") == 2);

  // 制御動詞 (*VERB) はキャプチャではない
  static_assert(count_capture_groups(R"((*MARK:foo)(a)(*ACCEPT)(b))") == 2);
  static_assert(count_capture_groups(R"((*FAIL)(a))") == 1);
  static_assert(count_capture_groups(R"((a)(*F)(b))") == 2);

  // コメント (?#...) は PCRE2 仕様どおり最初の ')' で終端する (ネストもエスケープもない)
  static_assert(count_capture_groups(R"((?# ( )(a))") == 1);
  static_assert(count_capture_groups(R"((?#\)(a))") == 1);
  static_assert(count_capture_groups(R"((?#has (paren)(a)(b))") == 2);

  // (*pla:...) 等のアサーション・atomic・script_run 系は本体を走査する非キャプチャグループ
  static_assert(count_capture_groups(R"((*pla:(a)))") == 1);
  static_assert(count_capture_groups(R"((*nla:(a)))") == 1);
  static_assert(count_capture_groups(R"((*plb:(a)))") == 1);
  static_assert(count_capture_groups(R"((*nlb:(a)))") == 1);
  static_assert(count_capture_groups(R"((*napla:(a)))") == 1);
  static_assert(count_capture_groups(R"((*naplb:(a)))") == 1);
  static_assert(count_capture_groups(R"((*atomic:(a)))") == 1);
  static_assert(count_capture_groups(R"((*sr:(a)))") == 1);
  static_assert(count_capture_groups(R"((*asr:(a)))") == 1);
  static_assert(count_capture_groups(R"((*script_run:(a)))") == 1);
  static_assert(count_capture_groups(R"((*atomic_script_run:(a)))") == 1);

  // (?C"...") 文字列コールアウト内の括弧は無視する
  static_assert(count_capture_groups(R"((?C"a(b)c")(a))") == 1);
  static_assert(count_capture_groups(R"((?C'a(b)c')(a))") == 1);

  // クラス先頭の空 \Q\E は class_start を維持し、直後の ']' はクラス終端にならない
  static_assert(count_capture_groups(R"([\Q\E](a))") == 0);
  static_assert(count_capture_groups(R"([\Q\E]x](a))") == 1);
  static_assert(count_capture_groups(R"([\E](a)](b))") == 1);
  static_assert(count_capture_groups(R"([\Q\E^](a)](b))") == 1);
  static_assert(count_capture_groups(R"([^^](a))") == 1);
  static_assert(count_capture_groups(R"((?<*(a)))") == 1);

  // 長名アサーション・scan_substring・文字列コールアウト (二重化/各種デリミタ)
  static_assert(count_capture_groups(R"P((*positive_lookahead:(a)))P") == 1);
  static_assert(count_capture_groups(R"P((a)(*scan_substring:(1)a)(b))P") == 2);
  static_assert(count_capture_groups(R"P((a)(*scs:(1)(b)))P") == 2);
  static_assert(count_capture_groups(R"P((?C"a""(b)""c")(a))P") == 1);
  static_assert(count_capture_groups(R"P((?C{a(b)c})(a))P") == 1);
  static_assert(count_capture_groups(R"P((?C"")(a))P") == 1);
  static_assert(count_capture_groups(R"P((*MARK:foo(bar)(a))P") == 1);

  // \Q...\E 内の ( ) はリテラル
  static_assert(count_capture_groups(R"(\Q(a)(b)\E(c))") == 1);
  static_assert(count_capture_groups(R"(\Q\(*\E(x)(y))") == 2);

  // 文字クラス内の \Q...\E
  static_assert(count_capture_groups(R"([\Q(a)\E](b))") == 1);

  // PCRE2_EXTENDED コメントと POSIX 文字クラス内の括弧
  static_assert(count_capture_groups("(?x)# (ignored)\n(a)") == 1);
  static_assert(count_capture_groups("(?x:# (ignored)\n(a))") == 1);
  static_assert(count_capture_groups(R"([[:alpha:](a)])") == 0);
  static_assert(count_capture_groups(R"([[.ch.](a)])") == 0);
  static_assert(count_capture_groups(R"([[=a=](a)])") == 0);
  // PCRE2 は閉じの無い POSIX 構文をリテラル '[' として扱い、裸の ']' でクラスを閉じる
  static_assert(count_capture_groups("[[:x](a)") == 1);
  static_assert(count_capture_groups("[[.x](a)") == 1);
  static_assert(count_capture_groups("[[=x](a)") == 1);
  static_assert(count_capture_groups("[[:alpha:b](x)") == 1);
  static_assert(count_capture_groups("[[:x]:]") == 0);
  // エスケープされた ']' は POSIX 構文の走査を止めない (PCRE2 は未知名として領域を消費する)
  static_assert(count_capture_groups("[[:\\]x:](a)") == 0);
  static_assert(count_capture_groups(R"((?x)# (a)
(b))") == 1);
  static_assert(count_capture_groups(R"((?xx)# (a)
(b))") == 1);
  static_assert(count_capture_groups(R"((?x)\#(a))") == 1);
  static_assert(count_capture_groups(R"((?x)[#(a)](b))") == 1);
  static_assert(count_capture_groups(R"((?x)# ignored
(a)(?-x)#(b))") == 2);
  static_assert(count_capture_groups(R"((?x:(?-x)# (a))#(b))") == 2);
  static_assert(count_capture_groups(R"((?n)(a)(b))") == 0);
  static_assert(count_capture_groups(R"((?n)(?<name>a)(b))") == 1);
  static_assert(count_capture_groups(R"((?n:(a)(b))") == 0);
  static_assert(count_capture_groups(R"((?n:(?<name>a)))") == 1);
  static_assert(count_capture_groups(R"((?i)(a)(b))") == 2);
  static_assert(count_capture_groups(R"((?m)(a)(b))") == 2);
  static_assert(count_capture_groups(R"((?r)(a)(b))") == 2);
  static_assert(count_capture_groups(R"((?s)(a)(b))") == 2);
  static_assert(count_capture_groups(R"((?J)(a)(b))") == 2);
  static_assert(count_capture_groups(R"((?U)(a)(b))") == 2);
  static_assert(count_capture_groups(R"((?n)(?^)(a)(b))") == 2);
  static_assert(count_capture_groups(R"((?n:(?^)(a)(b))") == 2);

  // branch reset (?|...) 内の最大キャプチャ数
  static_assert(count_capture_groups(R"((?|(a)(b)|(c)(d)))") == 2);
  static_assert(count_capture_groups(R"((?|(a)|(b)(c)))") == 2);
  static_assert(count_capture_groups(R"((?|(a)(b)(c)|(d)|(e)(f)))") == 3);
  // ブランチ 1: 1 個 (?:a) + (b) = 1、ブランチ 2: (c)(d)(e) = 3 → max = 3
  static_assert(count_capture_groups(R"((?|(?:a)(b)|(c)(d)(e)))") == 3);
  // ネスト: 外側ブランチ 1 は内側 (?|(a)|(b)(c)) = 2、外側ブランチ 2 は (d) = 1 → max = 2
  static_assert(count_capture_groups(R"((?|(?|(a)|(b)(c))|(d)))") == 2);

  // 制御動詞が閉じない場合はパターン末尾まで読み飛ばす
  static_assert(count_capture_groups(R"((a)(*MARK:no_close)") == 1);

  // H12: 64 超えのキャプチャ数を constexpr 経路で検証
  constexpr auto pat66 =
    "(a)(a)(a)(a)(a)(a)(a)(a)(a)(a)"  // 10
    "(a)(a)(a)(a)(a)(a)(a)(a)(a)(a)"  // 20
    "(a)(a)(a)(a)(a)(a)(a)(a)(a)(a)"  // 30
    "(a)(a)(a)(a)(a)(a)(a)(a)(a)(a)"  // 40
    "(a)(a)(a)(a)(a)(a)(a)(a)(a)(a)"  // 50
    "(a)(a)(a)(a)(a)(a)(a)(a)(a)(a)"  // 60
    "(a)(a)(a)(a)(a)(a)";             // 66
  static_assert(count_capture_groups(pat66) == 66);

  // H12: branch reset (?|...) でも 64 超えを検証
  constexpr auto br66 =
    "(?|(a)|(b))(?|(a)|(b))(?|(a)|(b))(?|(a)|(b))(?|(a)|(b))"  // 5
    "(?|(a)|(b))(?|(a)|(b))(?|(a)|(b))(?|(a)|(b))(?|(a)|(b))"  // 10
    "(?|(a)|(b))(?|(a)|(b))(?|(a)|(b))(?|(a)|(b))(?|(a)|(b))"  // 15
    "(?|(a)|(b))(?|(a)|(b))(?|(a)|(b))(?|(a)|(b))(?|(a)|(b))"  // 20
    "(?|(a)|(b))(?|(a)|(b))(?|(a)|(b))(?|(a)|(b))(?|(a)|(b))"  // 25
    "(?|(a)|(b))(?|(a)|(b))(?|(a)|(b))(?|(a)|(b))(?|(a)|(b))"  // 30
    "(?|(a)|(b))(?|(a)|(b))(?|(a)|(b))(?|(a)|(b))(?|(a)|(b))"  // 35
    "(?|(a)|(b))(?|(a)|(b))(?|(a)|(b))(?|(a)|(b))(?|(a)|(b))"  // 40
    "(?|(a)|(b))(?|(a)|(b))(?|(a)|(b))(?|(a)|(b))(?|(a)|(b))"  // 45
    "(?|(a)|(b))(?|(a)|(b))(?|(a)|(b))(?|(a)|(b))(?|(a)|(b))"  // 50
    "(?|(a)|(b))(?|(a)|(b))(?|(a)|(b))(?|(a)|(b))(?|(a)|(b))"  // 55
    "(?|(a)|(b))(?|(a)|(b))(?|(a)|(b))(?|(a)|(b))(?|(a)|(b))"  // 60
    "(?|(a)|(b))(?|(a)|(b))(?|(a)|(b))(?|(a)|(b))(?|(a)|(b))"  // 65
    "(?|(a)|(b))";                                               // 66
  static_assert(count_capture_groups(br66) == 66);

  // 条件付きグループ (?(cond)yes|no): 条件部の (cond) はキャプチャではない。
  // ただし (?=(a)) のようなアサーション条件内のキャプチャは数える。
  static_assert(count_capture_groups(R"((?(1)(a)|(b)))") == 2);
  static_assert(count_capture_groups(R"((?(DEFINE)(a))(b))") == 2);
  static_assert(count_capture_groups(R"((?(VERSION>=10.30)(a)|(b)))") == 2);
  static_assert(count_capture_groups(R"((?(R)(a)|(b)))") == 2);
  static_assert(count_capture_groups(R"((?(?=(a))a|b))") == 1);
  static_assert(count_capture_groups(R"((?(?=(a))(b)|(c)))") == 3);
  static_assert(count_capture_groups(R"((?(?!(a))(b)|(c)))") == 3);
  static_assert(count_capture_groups(R"((?(?<=a)(b)|(c)))") == 2);
  static_assert(count_capture_groups(R"((?(?<!a)(b)|(c)))") == 2);
  static_assert(count_capture_groups(R"((?(1)(?|(a)|(b))|(c)))") == 2);
  static_assert(count_capture_groups(R"((?(1)(a)|(b))(c))") == 3);
  static_assert(count_capture_groups(R"((?<name>x)(?(name)(a)|(b)))") == 3);
  static_assert(count_capture_groups(R"((?<name>x)(?(<name>)(a)|(b)))") == 3);
  static_assert(count_capture_groups(R"((?'name'x)(?('name')(a)|(b)))") == 3);
  static_assert(count_capture_groups(R"((a)(?(-1)(b)|(c)))") == 3);
  static_assert(count_capture_groups(R"((?<name>x)(?(R&name)(a)|(b)))") == 3);
  static_assert(count_capture_groups(R"((?(R1)(a)|(b)))") == 2);
  // 条件部を読み飛ばしても外側の group_depth / オプションスコープは崩れない
  static_assert(count_capture_groups(R"((?(1)(?n)(a)|(b))(c))") == 1);
  // (*pla:...) 形式のアサーション条件は (*VERB) 経路で走査する
  static_assert(count_capture_groups(R"((?(*pla:(?:a))(?n)(b)|(c))(d))") == 1);
  static_assert(count_capture_groups(R"((?(*pla:\))(?n)(b)|(c))(d))") == 1);
  static_assert(count_capture_groups(R"((?(1)") == 0);
  static_assert(count_capture_groups("(?(") == 0);

  auto const check_runtime = [](std::string_view const pat, size_t const expected) {
    auto const ctx = pcrepp::context<>::create(pat);
    REQUIRE(ctx.has_value());
    CHECK(count_capture_groups(pat) == expected);
    CHECK(count_capture_groups(pat) == ctx->capture_count());
  };
  check_runtime(R"((?(1)(a)|(b)))", 2);
  check_runtime(R"((?(DEFINE)(a))(b))", 2);
  check_runtime(R"((?(?=(a))(b)|(c)))", 3);
  check_runtime(R"((?(1)(?|(a)|(b))|(c)))", 2);
  check_runtime(R"((?(*pla:(?:a))(?n)(b)|(c))(d))", 1);
  check_runtime("(?|(?(*pla:(?:a))(b))|(c)(d))", 2);

  // branch reset (?|...) は同じ括弧深さの '|' でのみ番号をリセットする
  static_assert(count_capture_groups(R"((?|(a)(?:(b)|(c))|(d)))") == 3);
  static_assert(count_capture_groups(R"((?|(?:a(b)|(c))(d)|(e)))") == 3);
  static_assert(count_capture_groups(R"((?|(a)(?:(b)|(c))|(d)(e)))") == 3);
  static_assert(count_capture_groups(R"((?|(a)|(b)(?:(c)|(d)(e))))") == 4);
  static_assert(count_capture_groups(R"((?|(?(1)(a)|(b))|(c)))") == 2);
  static_assert(count_capture_groups(R"((?|(a)(?(1)(b)|(c))|(d)))") == 3);

  check_runtime(R"((?|(a)(?:(b)|(c))|(d)))", 3);
  check_runtime(R"((?|(?:a(b)|(c))(d)|(e)))", 3);
  check_runtime(R"((?|(a)|(b)(?:(c)|(d)(e))))", 4);
  check_runtime(R"((?|(?(1)(a)|(b))|(c)))", 2);
  check_runtime(R"((?|(a)(?:(b)|(c))|(d)(e)))", 3);
  check_runtime(R"((?|(a)(?(1)(b)|(c))|(d)))", 3);

  // ネストした (?|...) の復元とネスト括弧内 '|' の組み合わせ
  static_assert(count_capture_groups(R"((?|(?:(?|(a)|(b))|(c))|d))") == 2);
  static_assert(count_capture_groups(R"((?|((?|(a)|(b))|(c))|(d)))") == 3);
  static_assert(count_capture_groups(R"((?|(a)(?(1)(?|(b)|(c))|(d))|(e)))") == 3);
  static_assert(count_capture_groups(R"((?|(a)(b)|(?|(c)|(d))))") == 2);
  static_assert(count_capture_groups(R"((?|(a)(?|(b)|(c))|(d)))") == 2);
  static_assert(count_capture_groups(R"((?|(a)|(?|(b)(c)|(?|(d)|(e)))))") == 2);

  check_runtime(R"((?|(?:(?|(a)|(b))|(c))|d))", 2);
  check_runtime(R"((?|((?|(a)|(b))|(c))|(d)))", 3);
  check_runtime(R"((?|(a)(?(1)(?|(b)|(c))|(d))|(e)))", 3);
  check_runtime(R"((?|(a)(b)|(?|(c)|(d))))", 2);
  check_runtime(R"((?|(a)(?|(b)|(c))|(d)))", 2);
  check_runtime(R"((?|(a)|(?|(b)(c)|(?|(d)|(e)))))", 2);

  // PCRE2 の既定括弧ネスト上限 (250) に届く深い (?|...) ネスト
  auto constexpr make_deep_br = []<size_t Depth, bool CloseAll = true>() {
    std::array<char, Depth * 3uz + 3uz + (CloseAll ? Depth : 0uz)> buf{};
    auto                                                           n = 0uz;
    for (auto k = 0uz; k < Depth; ++k) {
      buf[n++] = '(';
      buf[n++] = '?';
      buf[n++] = '|';
    }
    buf[n++] = '(';
    buf[n++] = 'a';
    buf[n++] = ')';
    if constexpr (CloseAll) {
      for (auto k = 0uz; k < Depth; ++k) {
        buf[n++] = ')';
      }
    }
    return std::pair{buf, n};
  };
  constexpr auto br65    = make_deep_br.template operator()<65uz>();
  constexpr auto br249   = make_deep_br.template operator()<249uz>();
  constexpr auto br256   = make_deep_br.template operator()<256uz>();
  constexpr auto br257   = make_deep_br.template operator()<257uz>();
  constexpr auto br257uc = make_deep_br.template operator()<257uz, false>();
  static_assert(count_capture_groups(std::string_view{br65.first.data(), br65.second}) == 1);
  static_assert(count_capture_groups(std::string_view{br249.first.data(), br249.second}) == 1);
  // PCRE2 の括弧ネスト上限 (既定 250) を超えても構文上の数を返す (妥当性は PCRE2 コンパイルが判定する)
  static_assert(count_capture_groups(std::string_view{br256.first.data(), br256.second}) == 1);
  static_assert(count_capture_groups(std::string_view{br257.first.data(), br257.second}) == 0);
  static_assert(count_capture_groups(std::string_view{br257uc.first.data(), br257uc.second}) == 0);
  check_runtime(std::string_view{br65.first.data(), br65.second}, 1);
  // 249 段の PCRE2 コンパイルは WASM の実行時スタックを超えるため constexpr のみ検証する
}
