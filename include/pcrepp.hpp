#pragma once

#include <array>
#include <atomic>
#include <charconv>
#include <concepts>
#include <cstring>
#include <expected>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <ranges>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

#include <stdexcept>

// C++23 std::generator サポート確認
// 注意: __cpp_lib_generator は <generator> を include した後でしか定義されないため、
// 先にヘッダを取り込んでから機能テストマクロを判定する
#if __has_include(<generator>)
#include <generator>
#if __cpp_lib_generator >= 202207L
#define PCREPP_HAS_GENERATOR 1
#else
#define PCREPP_HAS_GENERATOR 0
#endif
#else
#define PCREPP_HAS_GENERATOR 0
#endif

// frozencharsのヘッダが存在する場合は型変換のためにインクルードする
#if __has_include(<frozenchars.hpp>)
#include <frozenchars.hpp>
#define PCREPP_HAS_FROZENCHARS
#elif __has_include(<frozenchars/frozenchars.hpp>)
#include <frozenchars/frozenchars.hpp>
#define PCREPP_HAS_FROZENCHARS
#endif

#include "fast_float/fast_float.h"

// 文字列リテラル NTTP（find<"a+"> など）との曖昧性回避のため、
// frozenchars の同名オーバーロードはデフォルト無効にする。
#ifndef PCREPP_ENABLE_FROZENCHARS_NTTP_OVERLOADS
#define PCREPP_ENABLE_FROZENCHARS_NTTP_OVERLOADS 0
#endif

#if defined(_MSC_VER)
#define PCREPP_NOINLINE __declspec(noinline)
#elif defined(__GNUC__) || defined(__clang__)
#define PCREPP_NOINLINE [[gnu::noinline]]
#else
#define PCREPP_NOINLINE
#endif

#ifndef PCRE2_CODE_UNIT_WIDTH
#define PCRE2_CODE_UNIT_WIDTH 8
#elif PCRE2_CODE_UNIT_WIDTH != 8
#error "pcrepp requires PCRE2_CODE_UNIT_WIDTH == 8"
#endif
#include "pcre2.h"

// Security: pcrepp requires PCRE2 >= 10.49.
// 10.49 には複数の upstream セキュリティ修正 (JIT/compile 系を含む) が含まれる。
// 特に growable JIT stack (pcre2_jit_stack_create/assign) を併用する実装では
// 影響範囲が広がるため、ライブラリ利用側でも 10.49 以降を前提にする。
#if !defined(PCRE2_MAJOR) || !defined(PCRE2_MINOR) || \
    (PCRE2_MAJOR < 10) || (PCRE2_MAJOR == 10 && PCRE2_MINOR < 49)
#error "pcrepp requires PCRE2 >= 10.49 (security fixes). Upgrade your PCRE2 installation."
#endif

namespace pcrepp {

/**
 * @brief consteval 経路の失敗通知およびランタイム失敗ハンドラ
 *
 * pcrepp は既定でランタイム例外なし（frozenchars 流儀）。
 * 実行時 API の失敗は `std::expected` で返るため、`-fno-exceptions` でもビルドできる。
 * コンパイル時評価での不正入力はコンパイルエラーになる。
 */
namespace detail {
  [[noreturn]] inline void consteval_fail(char const* msg) noexcept {
    (void)msg;
    std::abort();
  }
  [[noreturn]] inline void consteval_fail(std::exception const& e) noexcept {
    (void)e;
    std::abort();
  }
}  // namespace detail

#ifdef __cpp_exceptions
#define PCREPP_CONSTEVAL_FAIL(msg) throw(msg)
#else
#define PCREPP_CONSTEVAL_FAIL(msg) ::pcrepp::detail::consteval_fail(msg)
#endif


/**
 * @brief 高速化のためのオプション定数
 * バリデーション済みの文字列を扱う場合に、PCRE2 による UTF チェックをスキップできます。
 */
inline constexpr unsigned int no_utf_check = PCRE2_NO_UTF_CHECK;

/**
 * @brief pcre2_substitute の option には PCRE2 定数を直接使用する
 *
 * `context::replace(target, replacement, option)` の `option` に PCRE2 の置換フラグを組み合わせて使用する。
 * ```cpp
 * ctx.replace(target, "$1", PCRE2_SUBSTITUTE_GLOBAL | PCRE2_SUBSTITUTE_EXTENDED);
 * ```
 *
 * 主なフラグ:
 * - `PCRE2_SUBSTITUTE_GLOBAL` : 全箇所を置換する（デフォルト動作）
 * - `PCRE2_SUBSTITUTE_EXTENDED` : 置換文字列で $1、${1}、\U...\E 等の拡張構文を有効にする
 * - `PCRE2_SUBSTITUTE_OVERFLOW_LENGTH` : バッファ不足時に必要サイズを返す
 * - `PCRE2_SUBSTITUTE_REPLACEMENT_ONLY` : 置換後の文字列のみ返す（マッチしない部分を除外）
 * - `PCRE2_SUBSTITUTE_UNKNOWN_UNSET` : 未定義の名前付きキャプチャを空文字列として扱う
 * - `PCRE2_SUBSTITUTE_UNSET_EMPTY` : 未マッチのキャプチャグループを空文字列として扱う
 */

/**
 * @struct fixed_string
 * @brief NTTP用のコンパイル時文字列ラッパー
 *
 * テンプレート引数として正規表現パターンを指定するためのヘルパー型です。
 * char配列をコンパイル時に std::string_view に変換します。
 *
 * @tparam N 文字列の長さ（null終端を含む）
 */
template <size_t N>
struct fixed_string {
  std::array<char, N> value{};
  size_t              length = (N > 0uz ? N - 1uz : 0uz);

  /**
   * @brief コンストラクタ：文字列リテラルから初期化
   */
  constexpr fixed_string(char const (&src)[N]) {
    static_assert(N > 0uz, "fixed_string requires N > 0");
    std::ranges::copy(src, value.begin());
    length = N - 1uz;
  }

#ifdef PCREPP_HAS_FROZENCHARS
  /**
   * @brief コンストラクタ：frozenchars::FrozenString から初期化
   */
  template <size_t M>
  constexpr fixed_string(frozenchars::FrozenString<M> const& src) {
    static_assert(M <= N, "FrozenString capacity is too large");
    auto const s = src.sv();
    // 内容が capacity を超える場合は黙って切り詰めない
    // (切り詰めると「別パターン」として静的解析・コンパイルされてしまう)。
    // NTTP 用途では constexpr 評価されるため throw はコンパイルエラーになる
    if (s.size() >= N) {
      PCREPP_CONSTEVAL_FAIL("FrozenString content does not fit fixed_string capacity");
    }
    std::ranges::copy(s.begin(), s.end(), value.begin());
    value[s.size()] = '\0';
    length          = s.size();
  }
#endif

  /**
   * @brief 文字列を std::string_view に変換
   * @return null終端を除いた文字列ビュー
   */
  constexpr auto view() const noexcept -> std::string_view { return {value.data(), length}; }
};
template <size_t N>
fixed_string(char const (&)[N]) -> fixed_string<N>;

#ifdef PCREPP_HAS_FROZENCHARS
/**
 * @brief frozenchars::FrozenString を fixed_string に変換する
 */
template <size_t N>
constexpr auto to_fixed_string(frozenchars::FrozenString<N> const& fs) {
  return fixed_string<N>(fs);
}
#endif

template <typename T>
concept supported_integer_get_type =
    std::same_as<T, char> || std::same_as<T, signed char> || std::same_as<T, unsigned char> || std::same_as<T, short> || std::same_as<T, unsigned short> || std::same_as<T, int> ||
    std::same_as<T, unsigned int> || std::same_as<T, long> || std::same_as<T, unsigned long> || std::same_as<T, long long> || std::same_as<T, unsigned long long>;

template <typename T>
concept supported_match_result_get_type = std::same_as<T, std::string_view> || std::same_as<T, std::string> || std::same_as<T, float> || std::same_as<T, double> || supported_integer_get_type<T>;

template <typename T>
inline auto constexpr supported_match_result_get_is_nothrow = std::same_as<T, std::string_view> || std::same_as<T, float> || std::same_as<T, double> || supported_integer_get_type<T>;

struct match_result;

namespace detail {
  /**
   * @brief 文字クラス内の POSIX サブクラス構文 (`[[:name:]]` 等) の閉じが存在するか判定する
   *
   * PCRE2 の check_posix_syntax 相当。`'['` + 種別文字 (`':'`, `'.'`, `'='`) の直後から、
   * エスケープを読み飛ばしつつ、クラスを閉じる裸の `']'` より先に
   * 「sub_end + `']'`」が現れる場合のみ真を返す。
   * PCRE2 は閉じを持たない構文 (`[[:x]` 等) をリテラル `'['` として扱うため、
   * 呼び出し側は偽のとき領域として扱わず、既存の `']'` 処理でクラスを閉じる。
   */
  constexpr auto has_posix_sub_class_terminator(std::string_view const pattern, size_t const begin, char const sub_end) noexcept -> bool {
    for (auto i = begin; i < pattern.size(); ++i) {
      if (pattern[i] == '\\') {
        ++i;  // エスケープされた文字 (']' を含む) は構文上の ']' ではない
        continue;
      }
      if (pattern[i] == ']') {
        return false;  // 閉じより先に裸の ']': PCRE2 は '[' をリテラル扱いする
      }
      if (pattern[i] == sub_end && i + 1uz < pattern.size() && pattern[i + 1uz] == ']') {
        return true;
      }
    }
    return false;
  }

  /**
   * @brief 正規表現パターンのキャプチャグループ数を constexpr で計算
   *
   * 開き括弧を走査し、エスケープ・文字クラス・各種拡張構文を考慮して、
   * キャプチャグループ数を数えます。PCRE2 のセマンティクスに従い、
   * branch reset `(?|...)` については「各分岐の最大値」を採用します。
   *
   * 加算されるもの：
   * - `(...)` : 通常のキャプチャグループ
   * - `(?<name>...)` / `(?'name'...)` / `(?P<name>...)` : 名前付きキャプチャ
   *
   * 加算されないもの：
   * - `(?:...)` : 非キャプチャグループ
   * - `(?=...)` / `(?!...)` / `(?<=...)` / `(?<!...)` / `(?*...)` / `(?<*...)` : lookaround
   * - `(?>...)` : atomic group
   * - `(?#...)` : コメント (ネスト・エスケープなしで最初の `)` で終端)
   * - `(*VERB...)` (例: `(*MARK:foo)`, `(*FAIL)`, `(*ACCEPT)`, `(*F)`) : 制御動詞 (引数は最初の `)` まで)
   * - `(*pla:...)` / `(*atomic:...)` / `(*script_run:...)` / `(*scan_substring:(grouplist)...)` 等の非キャプチャグループ自身
     (本体は通常どおり走査し、内側のキャプチャは加算する)
   * - `(?C"...")` 文字列コールアウト内の括弧 (8 種のデリミタと二重化デリミタに対応)
   * - `(?|...)` 自身は非キャプチャ (内部の最大分岐キャプチャ数が採用される)
   * - `(?(cond)...)` / `(?R)` / `(?1)` 等の再帰・条件・部分式呼び出し
   * - エスケープされた括弧 `\(` / `\)`
   * - 文字クラスおよび POSIX クラス内 `[...]` の括弧
   * - `\Q...\E` で囲われた範囲の括弧
   * - PCRE2_EXTENDED で有効な `#...` 行コメント
   *
   * @attention 本関数は構文上のキャプチャ数を数えるのみで、パターンの妥当性は検証しない。
   * PCRE2 の括弧ネスト上限 (既定 250) を超えるパターンでも構文上の数を返し、
   * コンパイル可否は PCRE2 コンパイルが判定する。
   *
   * @attention 文字クラス内の POSIX サブクラス構文 (`[[:name:]]` 等) は、
   * 閉じ `sub_end]` がクラス内に存在する場合のみ領域として扱う。
   * PCRE2 は閉じを持たない構文 (`[[:x]` 等) をリテラル `'['` として扱うため、
   * その場合は既存の `']'` 処理でクラスを閉じる。
   */
  constexpr auto count_capture_groups(std::string_view const pattern) noexcept -> size_t {
    // (?|...) ブランチリセットの状態を保持するスタック要素。
    // - current : 現在のブランチで蓄積中のキャプチャ数
    // - max     : ブランチリセット内で観測された最大値
    // - depth   : ブランチリセット内で開いている括弧の深さ
    struct br_state {
      size_t current;
      size_t max;
      size_t depth;
    };

    /// @attention PCRE2 の既定括弧ネスト上限 (250) を超える容量を確保する。
    std::array<br_state, 256uz> br_stack{};
    auto                        capture_count = 0uz;  // 最終的なキャプチャ数
    auto                        br_depth      = 0uz;  // アクティブな (?|...) のネスト数 (0 = なし)
    auto                        br_current    = 0uz;  // 現在のブランチで数えたキャプチャ数
    auto                        br_max        = 0uz;  // 現在の (?|...) 内で最大だったブランチの値
    auto                        br_parens     = 0uz;  // 現在の (?|...) 内で開いている `(` の深さ

    // インライングループのオプション設定を閉じ括弧で元に戻すための状態。
    // PCRE2 のコンパイル可能な最大ネストより大きい固定容量を使い、constexpr でも
    // 失敗パターンに対する境界外アクセスを起こさない。
    std::array<bool, 4096uz> extended_stack{};
    std::array<bool, 4096uz> no_capture_stack{};
    auto                    group_depth         = 0uz;
    auto                    extended_mode       = false;
    auto                    no_capture_mode    = false;
    auto                    option_overflow_depth = 0uz;
    auto                    count_overflow        = false;
    auto                    in_extended_comment = false;

    auto in_class       = false;  // [...] 内
    auto in_literal     = false;  // \Q...\E 内
    auto in_comment     = false;  // (?#...) 内
    auto in_verb        = false;  // (*VERB...) 内
    auto escaped       = false;
    auto class_start   = false;
    auto class_negated = false;
    auto class_sub_end = '\0';  // POSIX [:...:] / [. ... .] / [=...=]

    auto const finalize_inner_branch_reset = [&]() -> size_t {
      // 現在の (?|...) を閉じるときの共通処理。
      // この (?|...) が生成するキャプチャ数 (= 各ブランチの最大値) を返す。
      br_max = (br_current > br_max) ? br_current : br_max;
      return br_max;
    };

    for (auto i = 0uz; i < pattern.size(); ++i) {
      auto const ch = pattern[i];

      // (?#comment) 内: PCRE2 仕様ではネストもエスケープもなく、最初の ) で終端する
      if (in_comment) {
        if (ch == ')') {
          in_comment = false;
        }
        continue;
      }

      // (*VERB) 内: 最初の ) で抜ける (動詞の引数に括弧ネストはない)
      if (in_verb) {
        if (ch == ')') {
          in_verb = false;
        }
        continue;
      }

      // \Q...\E 内: すべてリテラル (エスケープシーケンスは存在せず、\E のみが終端)
      if (in_literal) {
        if (ch == '\\' && i + 1uz < pattern.size() && pattern[i + 1uz] == 'E') {
          ++i;  // 'E' をスキップ
          in_literal = false;
        } else if (in_class) {
          // 空の \Q\E 以外はクラス先頭の ']' リテラル状態を解除する
          class_start = false;
        }
        continue;
      }

      // [...] 内
      if (in_class) {
        if (escaped) {
          escaped     = false;
          class_start = false;
          continue;
        }
        if (ch == '\\') {
          // クラス内でも \Q...\E は有効。空の \Q\E ではクラス先頭状態を維持する
          if (i + 1uz < pattern.size() && pattern[i + 1uz] == 'Q') {
            in_literal = true;
            ++i;  // Q 自体をスキップ
            continue;
          }
          // 単独の \E もゼロ幅で、クラス先頭状態を維持する
          if (i + 1uz < pattern.size() && pattern[i + 1uz] == 'E') {
            ++i;
            continue;
          }
          class_start = false;
          escaped = true;
          continue;
        }
        if (ch == '^' && class_start && !class_negated) {
          // 先頭 (空の \Q\E / \E の後を含む) の最初の ^ のみが否定修飾子
          class_negated = true;
          continue;
        }
        if (class_sub_end != '\0') {
          if (i + 1uz < pattern.size() && ch == class_sub_end && pattern[i + 1uz] == ']') {
            class_sub_end = '\0';
            class_start   = false;
            ++i;
          }
          continue;
        }
        if (ch == '[' && i + 1uz < pattern.size() && (pattern[i + 1uz] == ':' || pattern[i + 1uz] == '.' || pattern[i + 1uz] == '=')) {
          // 閉じ sub_end] が存在する場合のみ POSIX 領域として扱う。
          // PCRE2 は閉じの無い構文をリテラル '[' として扱うため、ここで武装しなければ
          // 既存の ']' 処理がクラスを閉じて PCRE2 と整合する。
          if (has_posix_sub_class_terminator(pattern, i + 2uz, pattern[i + 1uz])) {
            class_sub_end = pattern[i + 1uz];
            class_start   = false;
            ++i;
            continue;
          }
        }
        if (ch == ']' && !class_start) {
          in_class = false;
          class_sub_end = '\0';
        }
        class_start = false;
        continue;
      }

      if (in_extended_comment) {
        if (ch == '\r' || ch == '\n') {
          in_extended_comment = false;
        }
        continue;
      }

      // 通常モード
      if (escaped) {
        escaped = false;
        if (ch == 'Q') {
          in_literal = true;
        }
        continue;
      }
      if (ch == '\\') {
        escaped = true;
        continue;
      }
      if (ch == '[') {
        in_class      = true;
        class_start   = true;
        class_negated = false;
        continue;
      }
      if (extended_mode && ch == '#') {
        in_extended_comment = true;
        continue;
      }

      if (ch == '|') {
        if (br_depth > 0uz && br_parens == 0uz) {
          // (?| と同じ括弧深さの '|' でのみ分岐をリセットする
          br_max     = (br_current > br_max) ? br_current : br_max;
          br_current = 0uz;
        }
        continue;
      }

      if (ch == ')') {
        if (group_depth > 0uz) {
          --group_depth;
          if (option_overflow_depth > 0uz) {
            --option_overflow_depth;
          } else if (group_depth < extended_stack.size()) {
            extended_mode = extended_stack[group_depth];
            no_capture_mode = no_capture_stack[group_depth];
          }
        }
        if (br_depth > 0uz) {
          if (br_parens > 0uz) {
            --br_parens;  // 内側グループの閉じ
          } else {
            // (?|...) 自体の閉じ
            auto const inner_caps = finalize_inner_branch_reset();
            --br_depth;
            if (br_depth == 0uz) {
              // 最外の (?|) の閉じ: キャプチャ数を total に確定
              capture_count += inner_caps;
              br_current = 0uz;
              br_max     = 0uz;
              br_parens  = 0uz;
            } else {
              // ネストした内側の (?|...) の閉じ → 外側へ寄与
              auto const outer = br_stack[br_depth];
              br_current       = outer.current + inner_caps;
              br_max           = outer.max;
              br_parens        = outer.depth;
            }
          }
        }
        continue;
      }

      if (ch != '(') {
        continue;
      }

      // ch == '('

      // (?#comment)
      if (i + 2uz < pattern.size() && pattern[i + 1uz] == '?' && pattern[i + 2uz] == '#') {
        in_comment = true;
        i += 2uz;  // ?# をスキップ
        continue;
      }

      // (?C"..." ) 等の文字列コールアウト: 8 種のデリミタと二重化デリミタに対応し、
      // 文字列内の括弧を構文として解釈しない
      if (i + 3uz < pattern.size() && pattern[i + 1uz] == '?' && pattern[i + 2uz] == 'C') {
        auto const open     = pattern[i + 3uz];
        auto const close    = (open == '{') ? '}' : open;
        auto const is_delim = open == '"' || open == '\'' || open == '`' || open == '^' || open == '%' || open == '#' || open == '$' || open == '{';
        if (is_delim) {
          auto j = i + 4uz;
          while (j < pattern.size()) {
            if (pattern[j] == close) {
              if (j + 1uz < pattern.size() && pattern[j + 1uz] == close) {
                j += 2uz;  // 二重化されたデリミタはリテラル
                continue;
              }
              break;
            }
            ++j;
          }
          if (j < pattern.size() && j + 1uz < pattern.size() && pattern[j + 1uz] == ')') {
            // 有効な文字列コールアウトは閉じデリミタ + ')' まで消費する (グループ深度に影響しない)
            i = j + 1uz;
            continue;
          }
          // 不正な形のフォールバック: グループとして扱い、括弧の対応を保つ
          if (group_depth < extended_stack.size()) {
            extended_stack[group_depth]  = extended_mode;
            no_capture_stack[group_depth] = no_capture_mode;
          }
          ++group_depth;
          if (br_depth > 0uz) {
            ++br_parens;
          }
          i = (j < pattern.size()) ? j : pattern.size() - 1uz;
          continue;
        }
      }

      // (*VERB) または (*name:body) 形式の非キャプチャグループ
      if (i + 1uz < pattern.size() && pattern[i + 1uz] == '*') {
        auto const verb_start        = i + 2uz;
        auto       j                 = verb_start;
        while (j < pattern.size() && pattern[j] != ':' && pattern[j] != ')') {
          ++j;
        }
        auto const verb              = pattern.substr(verb_start, j - verb_start);
        auto const is_scan_substring = verb == "scan_substring" || verb == "scs";
        auto const is_group_like     = is_scan_substring || verb == "pla" || verb == "nla" || verb == "plb" || verb == "nlb" ||
                                       verb == "napla" || verb == "naplb" ||
                                       verb == "positive_lookahead" || verb == "negative_lookahead" ||
                                       verb == "positive_lookbehind" || verb == "negative_lookbehind" ||
                                       verb == "non_atomic_positive_lookahead" || verb == "non_atomic_positive_lookbehind" ||
                                       verb == "atomic" || verb == "sr" || verb == "asr" ||
                                       verb == "script_run" || verb == "atomic_script_run";
        if (j < pattern.size() && pattern[j] == ':' && is_group_like) {
          // 本体は通常グループと同様に走査する (内側のキャプチャは数える)
          if (group_depth < extended_stack.size()) {
            extended_stack[group_depth]  = extended_mode;
            no_capture_stack[group_depth] = no_capture_mode;
          }
          ++group_depth;
          if (br_depth > 0uz) {
            ++br_parens;
          }
          i = j;  // ':' までスキップ
          if (is_scan_substring && i + 1uz < pattern.size() && pattern[i + 1uz] == '(') {
            // ':' 直後の (grouplist) は参照リストでありキャプチャグループではない
            auto k = i + 2uz;
            while (k < pattern.size() && pattern[k] != ')') {
              ++k;
            }
            i = (k < pattern.size()) ? k : pattern.size() - 1uz;
          }
          continue;
        }
        in_verb = true;
        i += 1uz;  // * をスキップ
        continue;
      }

      // (?|...) branch reset
      if (i + 2uz < pattern.size() && pattern[i + 1uz] == '?' && pattern[i + 2uz] == '|') {
        if (group_depth < extended_stack.size()) {
          extended_stack[group_depth] = extended_mode;
          no_capture_stack[group_depth] = no_capture_mode;
        }
        ++group_depth;
        if (br_depth < br_stack.size()) {
          br_stack[br_depth] = {br_current, br_max, br_parens};
          ++br_depth;
          br_current = 0uz;
          br_max     = 0uz;
          br_parens  = 0uz;
        } else {
          // 不正な深いネスト: 範囲外アクセスを避け、0 を返す
          count_overflow = true;
        }
        i += 2uz;  // ?| をスキップ
        continue;
      }

      // (?x), (?-x), (?xx), (?i-x) 等のオプション設定。
      // 終端 ')' の設定は物理的な入れ子グループを作らず、
      // 終端 ':' の設定はこの後の通常グループ開始処理へ渡す。
      auto option_scope         = false;
      auto option_extended_mode = extended_mode;
      auto option_no_capture_mode = no_capture_mode;
      auto option_valid         = i + 1uz < pattern.size() && pattern[i + 1uz] == '?';
      if (option_valid) {
        auto p             = i + 2uz;
        auto after_hyphen  = false;
        auto has_hyphen    = false;
        auto reset_options = false;
        if (p < pattern.size() && pattern[p] == '^') {
          reset_options        = true;
          option_extended_mode = false;
          option_no_capture_mode = false;
          ++p;
        }
        while (p < pattern.size() && pattern[p] != ')' && pattern[p] != ':') {
          auto const option = pattern[p];
          if (option == '-') {
            if (has_hyphen || reset_options) {
              option_valid = false;
              break;
            }
            has_hyphen   = true;
            after_hyphen = true;
            ++p;
            continue;
          }

          auto recognized = true;
          switch (option) {
          case 'i':
          case 'm':
          case 'r':
          case 's':
          case 'J':
          case 'U':
            ++p;
            break;
          case 'n':
            option_no_capture_mode = !after_hyphen;
            ++p;
            break;
          case 'x':
            option_extended_mode = !after_hyphen;
            ++p;
            break;
          case 'a':
            ++p;
            if (p < pattern.size() && (pattern[p] == 'D' || pattern[p] == 'P' || pattern[p] == 'S' || pattern[p] == 'T' || pattern[p] == 'W')) {
              ++p;
            }
            break;
          default:
            recognized = false;
            break;
          }
          if (not recognized) {
            option_valid = false;
            break;
          }
        }
        if (option_valid && p < pattern.size() && (pattern[p] == ')' || pattern[p] == ':')) {
          if (pattern[p] == ')') {
            extended_mode = option_extended_mode;
            no_capture_mode = option_no_capture_mode;
            i             = p;
            continue;
          }
          option_scope = true;
        } else {
          option_valid = false;
        }
      }

      if (group_depth < extended_stack.size()) {
        extended_stack[group_depth] = extended_mode;
        no_capture_stack[group_depth] = no_capture_mode;
      }
      ++group_depth;
      if (option_scope) {
        if (group_depth >= extended_stack.size()) {
          option_overflow_depth = 1uz;
          count_overflow        = true;
          no_capture_mode       = false;
        }
        extended_mode = option_extended_mode;
        no_capture_mode = option_no_capture_mode;
      }

      // キャプチャ判定
      auto is_capture = false;
      if (i + 1uz >= pattern.size() || pattern[i + 1uz] != '?') {
        is_capture = not no_capture_mode;
      } else {
        // (?(cond)...) の非アサーション条件は番号/名前等の参照でありキャプチャではない。
        // 条件部の ')' まで読み飛ばし、`(?(` の group_depth だけを残す。
        // アサーション条件 (?=(...)) は内部のキャプチャを数えるため通常どおり走査する。
        // (*pla:...) 等は (*VERB) 経路へ渡し、条件部の括弧深度を崩さないようにする。
        if (i + 2uz < pattern.size() && pattern[i + 2uz] == '(' && (i + 3uz >= pattern.size() || (pattern[i + 3uz] != '?' && pattern[i + 3uz] != '*'))) {
          auto closed = false;
          for (auto j = i + 3uz; j < pattern.size(); ++j) {
            if (pattern[j] == ')') {
              i      = j;
              closed = true;
              break;
            }
          }
          if (not closed) {
            i = pattern.size() - 1uz;
          }
        } else if (i + 2uz < pattern.size()) {
          // (?...) 系: 名前付きキャプチャなら true
          auto const marker = pattern[i + 2uz];
          if (marker == '<') {
            if (i + 3uz < pattern.size()) {
              auto const next = pattern[i + 3uz];
              if (next != '=' && next != '!' && next != '*') {
                is_capture = true;  // (?<name>...)
              }
            }
          } else if (marker == '\'') {
            is_capture = true;  // (?'name'...)
          } else if (marker == 'P') {
            if (i + 3uz < pattern.size() && pattern[i + 3uz] == '<') {
              is_capture = true;  // (?P<name>...)
            }
          }
          // (?:) (?=) (?!...) (?>...) (?<=) (?<!) (?(... (?R) (?1) は非キャプチャ
        }
      }

      // ブランチリセット内の場合: どのグループも (キャプチャ・非キャプチャ問わず)
      // `(` の入れ子を追跡する必要がある。キャプチャならカウンタも増やす。
      if (br_depth > 0uz) {
        ++br_parens;
        if (is_capture) {
          ++br_current;
        }
      } else if (is_capture) {
        ++capture_count;
      }
    }

    // 閉じられていない (?| がある場合 (フォールバック): 現在の最大値を total に加算
    if (br_depth > 0uz) {
      auto pending = finalize_inner_branch_reset();
      // ネストした未閉じスタックをフラットに加算
      for (auto d = br_depth; d > 0uz; --d) {
        auto const outer = br_stack[d - 1uz];
        pending += outer.current;
      }
      capture_count += pending;
    }

    return count_overflow ? 0uz : capture_count;
  }

  /**
   * @brief N個の std::string_view からなるタプル型を生成するメタ関数
   * @tparam T 要素型（通常は std::string_view）
   * @tparam Is インデックスシーケンス
   */
  template <typename T, size_t>
  struct same_type {
    using type = T;
  };

  /**
   * @brief N個の std::string_view をまとめたタプル型（内部実装用）
   * @tparam T 要素型
   * @tparam Is インデックスシーケンス
   */
  template <typename T, size_t... Is>
  auto make_repeated_tuple_type_impl(std::index_sequence<Is...>) noexcept -> std::tuple<typename same_type<T, Is>::type...>;

  /**
   * @brief N個の std::string_view をまとめたタプル型
   * @tparam N タプルの要素数
   */
  template <size_t N>
  using string_view_tuple_t = decltype(make_repeated_tuple_type_impl<std::string_view>(std::make_index_sequence<N>{}));

  /**
   * @brief マッチ結果を表すタプル型：bool（マッチ成否） + N個の std::string_view
   * @tparam N キャプチャグループ数
   */
  template <size_t N>
  using nttp_match_tuple_t = string_view_tuple_t<N>;

  /**
   * @brief 整数型パースのコア実装
   * @tparam T パース対象の整数型
   * @param sv パース対象の文字列
   * @return パース結果とエラーコード
   */
  template <supported_integer_get_type T>
  auto parse_integer_core(std::string_view const sv) noexcept -> std::pair<T, bool> {
    auto value           = T{};
    auto const [ptr, ec] = std::from_chars(sv.data(), sv.data() + sv.size(), value);
    return {value, ec == std::errc{} && ptr == sv.data() + sv.size()};
  }

  template <supported_integer_get_type T>
  auto parse_integer(std::string_view const sv) noexcept -> T {
    auto const [value, ok] = parse_integer_core<T>(sv);
    return ok ? value : T{};
  }

  template <supported_integer_get_type T>
  auto try_parse_integer(std::string_view const sv) noexcept -> std::optional<T> {
    auto const [value, ok] = parse_integer_core<T>(sv);
    return ok ? std::optional<T>{value} : std::nullopt;
  }

  /**
   * @brief 浮動小数点型パースのコア実装
   * @tparam T パース対象の浮動小数点型
   * @param sv パース対象の文字列
   * @return パース結果とエラーコード
   */
  template <typename T>
    requires(std::same_as<T, float> || std::same_as<T, double>)
  auto parse_floating_core(std::string_view const sv) noexcept -> std::pair<T, bool> {
    auto       value  = T{};
    auto const result = fast_float::from_chars(sv.data(), sv.data() + sv.size(), value);
    return {value, result.ec == std::errc{} && result.ptr == sv.data() + sv.size()};
  }

  template <typename T>
    requires(std::same_as<T, float> || std::same_as<T, double>)
  auto parse_floating(std::string_view const sv) noexcept -> T {
    auto const [value, ok] = parse_floating_core<T>(sv);
    return ok ? value : T{};
  }

  template <typename T>
    requires(std::same_as<T, float> || std::same_as<T, double>)
  auto try_parse_floating(std::string_view const sv) noexcept -> std::optional<T> {
    auto const [value, ok] = parse_floating_core<T>(sv);
    return ok ? std::optional<T>{value} : std::nullopt;
  }

  struct tls_match_data_cache {
    pcre2_match_data* data          = nullptr;
    uint32_t          capture_count = 0;

    ~tls_match_data_cache() {
      if (data) {
        pcre2_match_data_free(data);
      }
    }

    auto get(pcre2_code const* const code) -> pcre2_match_data* {
      auto cc = uint32_t{};
      pcre2_pattern_info(code, PCRE2_INFO_CAPTURECOUNT, &cc);
      return get(code, cc);
    }

    auto get(pcre2_code const* const code, uint32_t const known_capture_count) -> pcre2_match_data* {
      if (not data || known_capture_count > capture_count) {
        if (data) {
          pcre2_match_data_free(data);
          data = nullptr;
        }
        data          = pcre2_match_data_create_from_pattern(code, nullptr);
        capture_count = known_capture_count;
      }
      return data;
    }
  };

  inline auto tls_match_data_cache_ref() -> tls_match_data_cache& {
    static thread_local tls_match_data_cache cache;
    return cache;
  }

  inline auto get_tls_match_data(pcre2_code const* const code) -> pcre2_match_data* {
    return tls_match_data_cache_ref().get(code);
  }

  /// @brief キャプチャ数が既知の場合に pcre2_pattern_info を省略して TLS バッファを取得する
  inline auto get_tls_match_data(pcre2_code const* const code, uint32_t const capture_count) -> pcre2_match_data* {
    return tls_match_data_cache_ref().get(code, capture_count);
  }

#ifdef PCREPP_ENABLE_TEST_HOOKS
  using jit_compile_fn = int (*)(pcre2_code*, uint32_t) noexcept;

  /// @brief テスト用フック: PCREPP_ENABLE_TEST_HOOKS 定義時のみ有効 (通常は nullptr)
  inline thread_local jit_compile_fn jit_compile_factory = nullptr;

  /// @brief JIT コンパイルを実行する (テストフックで差し替え可能)
  inline auto compile_jit(pcre2_code* const code, uint32_t const flags) noexcept -> int {
    if (jit_compile_factory) {
      return jit_compile_factory(code, flags);
    }
    return pcre2_jit_compile(code, flags);
  }
#else
  /// @brief JIT コンパイルを実行する
  inline auto compile_jit(pcre2_code* const code, uint32_t const flags) noexcept -> int {
    return pcre2_jit_compile(code, flags);
  }
#endif

  /// @brief デフォルト構築 std::string_view の nullptr を PCRE2 が拒否しないよう空文字リテラルへフォールバックする
  inline auto to_pcre2_sptr(std::string_view const sv) noexcept -> PCRE2_SPTR8 {
    return reinterpret_cast<PCRE2_SPTR8>(sv.data() ? sv.data() : "");
  }

  /**
   * @brief pcre2_match() の負値エラーコードまたは 0 (ovector 不足) からエラーメッセージを生成する
   *
   * 成功パスにエラー生成コードが露出しないよう noinline で切り出す。
   */
  [[nodiscard]] PCREPP_NOINLINE inline auto make_match_error(int const rc) -> std::unexpected<std::string> {
    if (rc == 0) {
      return std::unexpected{std::string{"Match error: ovector too small to hold all captured substrings"}};
    }
    auto       msg  = std::array<PCRE2_UCHAR8, 256uz>{};
    auto const mrc  = pcre2_get_error_message(rc, msg.data(), msg.size());
    auto const text = (mrc >= 0) ? std::string{reinterpret_cast<char const*>(msg.data())} : std::string{"Unknown error"};
    return std::unexpected{"Match error at code " + std::to_string(rc) + ": " + text};
  }

  /**
   * @brief pcre2_substring_number_from_name は NUL 終端文字列を要求するため、
   *        std::string_view を内部バッファにコピーして NUL 終端したうえで呼び出す。
   *
   * 名前が空・255 バイト超・埋め込み NUL を含む場合、または code が null の場合は
   * PCRE2_ERROR_NOSUBSTRING (-49) を返す。
   * PCRE2 のキャプチャ名最大長はデフォルト 128 (MAX_NAME_SIZE) のため 255 バイト上限とし、
   * noexcept 呼び出し元でヒープ確保 (std::bad_alloc) を起こさない。
   */
  inline auto lookup_named_capture(pcre2_code const* code, std::string_view const name) noexcept -> int {
    if (not code || name.empty() || name.size() > 255uz || name.find('\0') != std::string_view::npos) {
      return PCRE2_ERROR_NOSUBSTRING;
    }
    auto buf = std::array<char, 256uz>{};
    std::ranges::copy(name, buf.begin());
    buf[name.size()] = '\0';
    return pcre2_substring_number_from_name(code, reinterpret_cast<PCRE2_SPTR8>(buf.data()));
  }

  /// @brief マッチオフセットが対象文字列の範囲内で単調に並んでいるかを検証する
  ///
  /// lookaround 内の `\K` などにより PCRE2 が start > end や start < min_pos を返す場合がある
  /// @param min_pos すでに出力済みの位置（split では last）
  /// @param start マッチ開始オフセット
  /// @param end マッチ終了オフセット
  /// @param target_size 対象文字列の長さ
  inline constexpr auto valid_match_offsets(size_t const min_pos, size_t const start, size_t const end, size_t const target_size) noexcept -> bool {
    return start != PCRE2_UNSET && end != PCRE2_UNSET && min_pos <= start && start <= end && end <= target_size;
  }

  /**
   * @brief match_range / iterator が共有するエラー状態
   *
   * エラーは最初の 1 回だけ記録し、それ以降は変更しない。const match_range を複数スレッドで
   * 反復してもメッセージが書き換わらないため、取得した string_view も有効。
   */
  struct match_error_state {
    std::atomic<std::string*> message{nullptr};

    match_error_state()                                            = default;
    match_error_state(match_error_state const&)                    = delete;
    match_error_state(match_error_state&&)                         = delete;
    auto operator=(match_error_state const&) -> match_error_state& = delete;
    auto operator=(match_error_state&&) -> match_error_state&      = delete;
    ~match_error_state() { delete message.load(std::memory_order_relaxed); }

    auto set(std::string_view const msg) -> void {
      if (msg.empty() || message.load(std::memory_order_relaxed) != nullptr) {
        return;
      }
      auto* p        = new std::string{msg};
      auto* expected = static_cast<std::string*>(nullptr);
      if (not message.compare_exchange_strong(expected, p, std::memory_order_release, std::memory_order_relaxed)) {
        delete p;
      }
    }

    auto get() const noexcept -> std::string_view {
      auto const* p = message.load(std::memory_order_acquire);
      return p ? std::string_view{*p} : std::string_view{};
    }
  };

#ifdef PCREPP_ENABLE_TEST_HOOKS
  using match_context_factory_fn = pcre2_match_context* (*)() noexcept;

  /// @brief テスト用フック: 非 null の場合は match context 生成に使用する (通常は nullptr)
  inline std::atomic<match_context_factory_fn> match_context_factory{nullptr};

  /// @brief match context を生成する (テストフックで差し替え可能、OOM 時は nullptr)
  inline auto create_match_context() noexcept -> pcre2_match_context* {
    if (auto const factory = match_context_factory.load(std::memory_order_acquire)) {
      return factory();
    }
    return pcre2_match_context_create(nullptr);
  }
#else
  /// @brief match context を生成する (OOM 時は nullptr)
  inline auto create_match_context() noexcept -> pcre2_match_context* {
    return pcre2_match_context_create(nullptr);
  }
#endif

  inline auto checked_ovector_view(size_t const* const ovector, size_t const ovector_count, size_t const index, std::string_view const target) noexcept -> std::string_view {
    if (not ovector || index >= ovector_count) {
      return {};
    }
    auto const s = ovector[index * 2uz];
    auto const e = ovector[index * 2uz + 1uz];
    if (s == PCRE2_UNSET || e == PCRE2_UNSET || s > e || e > target.size()) {
      return {};
    }
    return target.substr(s, e - s);
  }

  /**
   * @brief pcre2_next_match() の戻り値コードを解釈する
   * @return 次のマッチあり = true、なし = false、負のエラーコード = unexpected
   */
  inline auto interpret_next_match_rc(int const rc) -> std::expected<bool, std::string> {
    if (rc > 0) {
      return true;
    }
    if (rc == 0) {
      return false;
    }
    auto       msg  = std::array<PCRE2_UCHAR8, 256uz>{};
    auto const mrc  = pcre2_get_error_message(rc, msg.data(), msg.size());
    auto const text = (mrc >= 0) ? std::string{reinterpret_cast<char const*>(msg.data())} : std::string{"Unknown error"};
    return std::unexpected{"Next match error (code " + std::to_string(rc) + "): " + text};
  }

  /**
   * @brief pcre2_next_match() を呼び出して戻り値を解釈する
   * @return 次のマッチあり = true、なし = false、エラー = unexpected
   */
  inline auto next_match(pcre2_match_data* const md, PCRE2_SIZE& next_pos, uint32_t& next_options) -> std::expected<bool, std::string> {
    if (not md) {
      return std::unexpected{"Match data is null."};
    }
    return interpret_next_match_rc(pcre2_next_match(md, &next_pos, &next_options));
  }
}  // namespace detail

struct use_tls_t {};
inline constexpr auto use_tls = use_tls_t{};


template <bool UseJIT, unsigned JITFlags = PCRE2_JIT_COMPLETE>
struct iterator;

template <bool UseJIT = true, unsigned JITFlags = PCRE2_JIT_COMPLETE>
struct context;

/**
 * @struct match_result
 * @brief 個別のマッチング結果と状態を保持する構造体
 */
struct match_result {
  struct data_holder {
    std::shared_ptr<pcre2_code> code_owner;
    pcre2_code const*           code          = nullptr;
    pcre2_match_data*           data          = nullptr;
    size_t*                     ovector       = nullptr;
    size_t                      ovector_count = 0uz;    ///< pcre2_get_ovector_count(data) のキャッシュ（get_view の範囲チェック用）
    std::string_view            target        = {};     ///< @brief 非所有。get() コール時点で元の文字列が生存している必要あり
    bool                        matched       = false;  ///< @brief data の割り当てとは独立した実際のマッチ状態

    explicit data_holder(std::shared_ptr<pcre2_code> owner) : code_owner(std::move(owner)), code(code_owner.get()) {
      if (code) {
        data          = pcre2_match_data_create_from_pattern(code, nullptr);
        ovector       = data ? pcre2_get_ovector_pointer(data) : nullptr;
        ovector_count = data ? static_cast<size_t>(pcre2_get_ovector_count(data)) : 0uz;
      }
    }

    /// @brief 指定容量で pcre2_match_data を新規確保する（コピー・oversized 用）
    data_holder(std::shared_ptr<pcre2_code> owner, size_t const capacity) : code_owner(std::move(owner)), code(code_owner.get()) {
      if (code && capacity > 0uz) {
        data          = pcre2_match_data_create(static_cast<uint32_t>(capacity), nullptr);
        ovector       = data ? pcre2_get_ovector_pointer(data) : nullptr;
        ovector_count = data ? static_cast<size_t>(pcre2_get_ovector_count(data)) : 0uz;
      }
    }

    ~data_holder() {
      if (data) {
        pcre2_match_data_free(data);
      }
    }
  };
  std::shared_ptr<data_holder> holder;

  match_result() = default;
  template <bool UseJIT, unsigned JITFlags>
  match_result(context<UseJIT, JITFlags> const& ctx);
  template <bool UseJIT, unsigned JITFlags>
  match_result(context<UseJIT, JITFlags> const& ctx, size_t const oversized_capture_count);

  /**
   * @brief other の内容をこのオブジェクトにコピーする共通ヘルパ
   * @param other コピー元
   */
  void copy_from(match_result const& other) {
    if (other.holder && other.holder->code_owner && other.holder->code) {
      holder = std::make_shared<data_holder>(other.holder->code_owner, other.holder->ovector_count);
      if (other.holder->matched && holder->data) {
        copy_ovector(holder->ovector, holder->data, other.holder->ovector, other.holder->data);
        holder->target  = other.holder->target;
        holder->matched = true;
      }
    } else {
      holder.reset();
    }
  }

  match_result(match_result const& other) { copy_from(other); }

  auto operator=(match_result const& other) -> match_result& {
    if (this != &other) {
      copy_from(other);
    }
    return *this;
  }

  match_result(match_result&&) noexcept                    = default;
  auto operator=(match_result&&) noexcept -> match_result& = default;

  /**
   * @brief 指定したインデックスのグループ文字列を取得する
   */
  template <supported_match_result_get_type T = std::string_view>
  auto get(size_t const index) const noexcept(supported_match_result_get_is_nothrow<T>) -> T {
    auto const sv = get_view(index);
    if constexpr (std::same_as<T, std::string_view>) {
      return sv;
    } else if constexpr (std::same_as<T, std::string>) {
      return std::string{sv};
    } else if constexpr (supported_integer_get_type<T>) {
      return detail::parse_integer<T>(sv);
    } else {
      return detail::parse_floating<T>(sv);
    }
  }

  /**
   * @brief 名前付きキャプチャグループを取得する
   *
   * name は NUL 終端されていなくても安全 (内部で NUL 終端バッファにコピーする)
   */
  template <supported_match_result_get_type T = std::string_view>
  auto get(std::string_view const name) const noexcept(supported_match_result_get_is_nothrow<T>) -> T {
    if (not static_cast<bool>(*this)) {
      return T{};
    }
    auto const index = detail::lookup_named_capture(holder->code, name);
    if (index < 0) {
      return T{};
    }
    return get<T>(static_cast<size_t>(index));
  }

  /**
   * @brief 数値型を std::optional として取得する (変換失敗を std::nullopt で判別可能)
   *
   * 文字列・浮動小数点型は `T` ではなく `std::optional<T>` を返す。
   * 対応しない型を指定するとコンパイルエラー。
   */
  template <supported_integer_get_type T>
  auto try_get(size_t const index) const noexcept -> std::optional<T> {
    auto const sv = get_view(index);
    if (sv.empty()) {
      // マッチ範囲外 / 未マッチ / 値なし
      return std::nullopt;
    }
    return detail::try_parse_integer<T>(sv);
  }
  template <typename T>
    requires(std::same_as<T, float> || std::same_as<T, double>)
  auto try_get(size_t const index) const noexcept -> std::optional<T> {
    auto const sv = get_view(index);
    if (sv.empty()) {
      return std::nullopt;
    }
    return detail::try_parse_floating<T>(sv);
  }

  /**
   * @brief std::string_view 版 try_get — アンマッチは nullopt、空マッチは optional{""}
   *
   * `PCRE2_UNSET` を直接確認することで空マッチとアンマッチを区別する。
   */
  template <typename T>
    requires std::same_as<T, std::string_view>
  auto try_get(size_t const index) const noexcept -> std::optional<std::string_view> {
    return try_get_view(index);
  }

  /**
   * @brief std::string 版 try_get — アンマッチは nullopt、空マッチは optional{""}
   */
  template <typename T>
    requires std::same_as<T, std::string>
  auto try_get(size_t const index) const -> std::optional<std::string> {
    auto sv = try_get<std::string_view>(index);
    if (not sv)
      return std::nullopt;
    return std::string{*sv};
  }

  /**
   * @brief 名前付きグループの数値型を std::optional として取得
   */
  template <supported_integer_get_type T>
  auto try_get(std::string_view const name) const noexcept -> std::optional<T> {
    if (not static_cast<bool>(*this)) {
      return std::nullopt;
    }
    auto const index = detail::lookup_named_capture(holder->code, name);
    if (index < 0) {
      return std::nullopt;
    }
    return try_get<T>(static_cast<size_t>(index));
  }
  template <typename T>
    requires(std::same_as<T, float> || std::same_as<T, double>)
  auto try_get(std::string_view const name) const noexcept -> std::optional<T> {
    if (not static_cast<bool>(*this)) {
      return std::nullopt;
    }
    auto const index = detail::lookup_named_capture(holder->code, name);
    if (index < 0) {
      return std::nullopt;
    }
    return try_get<T>(static_cast<size_t>(index));
  }

  /**
   * @brief std::string_view 版 try_get (名前指定) — アンマッチは nullopt
   */
  template <typename T>
    requires std::same_as<T, std::string_view>
  auto try_get(std::string_view const name) const noexcept -> std::optional<std::string_view> {
    if (not static_cast<bool>(*this))
      return std::nullopt;
    auto const idx = detail::lookup_named_capture(holder->code, name);
    if (idx < 0)
      return std::nullopt;
    return try_get<std::string_view>(static_cast<size_t>(idx));
  }

  /**
   * @brief std::string 版 try_get (名前指定) — アンマッチは nullopt
   */
  template <typename T>
    requires std::same_as<T, std::string>
  auto try_get(std::string_view const name) const -> std::optional<std::string> {
    auto sv = try_get<std::string_view>(name);
    if (not sv)
      return std::nullopt;
    return std::string{*sv};
  }

  /**
   * @brief match_result を N 要素タプルに変換（構造化束縛用）
   * @tparam N グループ数（全体マッチ + キャプチャ数）
   * @note 実装は detail::match_result_to_tuple を使用するため、.hpp 末尾に out-of-line 定義
   */
  template <size_t N>
  auto to_tuple() const noexcept -> detail::string_view_tuple_t<N>;

  /// @brief インデックスでキャプチャを取得する。範囲外の場合は空文字列を返す（例外なし）
  auto operator[](size_t const index) const noexcept -> std::string_view { return get(index); }
  /// @brief インデックスでキャプチャを取得する。負値または範囲外は空文字列を返す（例外なし）
  auto operator[](int const index) const noexcept -> std::string_view {
    if (index < 0) {
      return {};
    }
    return get(static_cast<size_t>(index));
  }
  auto     operator[](std::string_view const name) const noexcept -> std::string_view { return get(name); }
  explicit operator bool() const noexcept { return holder && holder->matched && holder->code_owner && holder->code && holder->data; }
  /// @brief コンパイル済み正規表現コードへのポインタを返す
  auto get_code() const noexcept -> pcre2_code const* { return holder ? holder->code : nullptr; }
  /// @brief 全体マッチ + キャプチャグループの総数を返す (= capture_count + 1)
  auto size() const noexcept -> size_t { return static_cast<bool>(*this) ? holder->ovector_count : 0uz; }

  // イテレーション対応
  struct group_iterator {
    using iterator_concept  = std::forward_iterator_tag;
    using iterator_category = std::input_iterator_tag;
    using value_type        = std::string_view;
    using difference_type   = std::ptrdiff_t;
    using pointer           = void;
    using reference         = value_type;

    match_result const* res   = nullptr;
    size_t              index = 0uz;

    auto operator++() noexcept -> group_iterator& {
      ++index;
      return *this;
    }
    auto operator++(int) noexcept -> group_iterator {
      auto tmp = *this;
      ++(*this);
      return tmp;
    }
    auto operator*() const noexcept -> std::string_view { return res->get(index); }
    auto operator==(group_iterator const& other) const noexcept -> bool { return index == other.index; }
  };

  auto begin() const noexcept -> group_iterator { return {this, 0uz}; }
  auto end() const noexcept -> group_iterator { return {this, size()}; }

  auto start_pos() const noexcept -> size_t { return static_cast<bool>(*this) ? holder->ovector[0] : 0uz; }
  auto end_pos() const noexcept -> size_t { return static_cast<bool>(*this) ? holder->ovector[1] : 0uz; }

  /// @brief コンパイル時インデックス用の取得。実行時境界検査は省略しない
  auto get_view_unchecked(size_t const index) const noexcept -> std::string_view { return get_view(index); }

  private:
  /**
   * @brief ovector を宛先容量に収まる範囲でコピーする
   */
  static auto copy_ovector(size_t* const dst_ovector, pcre2_match_data* const dst_data, size_t const* const src_ovector, pcre2_match_data* const src_data) noexcept -> void {
    if (not dst_ovector || not dst_data || not src_ovector || not src_data) {
      return;
    }
    auto const dst_count  = static_cast<size_t>(pcre2_get_ovector_count(dst_data));
    auto const src_count  = static_cast<size_t>(pcre2_get_ovector_count(src_data));
    auto const pair_count = (dst_count < src_count) ? dst_count : src_count;
    std::memcpy(dst_ovector, src_ovector, sizeof(size_t) * pair_count * 2uz);
    for (auto const i : std::views::iota(pair_count * 2uz, dst_count * 2uz)) {
      dst_ovector[i] = PCRE2_UNSET;
    }
  }

  match_result(std::shared_ptr<pcre2_code> const& code_owner, pcre2_match_data* const src_data, std::string_view const target) {
    if (code_owner && src_data) {
      holder = std::make_shared<data_holder>(code_owner);
      if (holder->data) {
        copy_ovector(holder->ovector, holder->data, pcre2_get_ovector_pointer(src_data), src_data);
        holder->target  = target;
        holder->matched = true;
      }
    }
  }

  auto try_get_view(size_t const index) const noexcept -> std::optional<std::string_view> {
    if (not static_cast<bool>(*this) || not holder->ovector) {
      return std::nullopt;
    }
    if (index >= holder->ovector_count)
      return std::nullopt;
    auto const s = holder->ovector[index * 2uz];
    auto const e = holder->ovector[index * 2uz + 1uz];
    if (s == PCRE2_UNSET || e == PCRE2_UNSET)
      return std::nullopt;
    if (s > e || e > holder->target.size())
      return std::nullopt;
    return holder->target.substr(s, e - s);
  }

  auto get_view(size_t const index) const noexcept -> std::string_view {
    if (not static_cast<bool>(*this) || not holder->ovector) {
      return {};
    }
    return detail::checked_ovector_view(holder->ovector, holder->ovector_count, index, holder->target);
  }

  explicit match_result(std::shared_ptr<pcre2_code> const& code_owner) {
    if (code_owner) {
      holder = std::make_shared<data_holder>(code_owner);
    }
  }

  auto get_ovector() const noexcept -> size_t* { return holder ? holder->ovector : nullptr; }
  auto get_data() const noexcept -> pcre2_match_data* { return holder ? holder->data : nullptr; }
  auto set_match(std::string_view const t) noexcept {
    if (holder) {
      holder->target  = t;
      holder->matched = true;
    }
  }

  /// @brief 次の実際のマッチ試行前に公開可能な旧状態を消去する
  auto clear_match() noexcept {
    if (not holder) {
      return;
    }
    holder->matched = false;
    holder->target  = {};
  }

  template <bool UseJIT, unsigned JITFlags>
  friend struct iterator;
  template <bool UseJIT, unsigned JITFlags>
  friend struct context;
};

namespace detail {
  /**
   * @brief match_result をタプルに変換（内部実装用）
   *
   * match_result の各キャプチャグループを std::get<> でアクセス可能なタプルに変換します。
   *
   * @tparam N タプルの要素数（全体マッチ + キャプチャ数）
   * @tparam Is インデックスシーケンス
   * @param mr マッチ結果
   * @return 全体マッチ + 各キャプチャグループを含むタプル
   */
  template <size_t N, size_t... Is>
  auto match_result_to_tuple_impl(match_result const& mr, std::index_sequence<Is...>) noexcept -> nttp_match_tuple_t<N> {
    return std::make_tuple(mr.get_view_unchecked(Is)...);
  }

  /**
   * @brief match_result をタプルに変換（パブリック用）
   *
   * @tparam N タプルの要素数（全体マッチ + キャプチャ数）
   * @param mr マッチ結果
   * @return 全体マッチ + 各キャプチャグループを含むタプル
   */
  template <size_t N>
  auto match_result_to_tuple(match_result const& mr) noexcept -> nttp_match_tuple_t<N> {
    return match_result_to_tuple_impl<N>(mr, std::make_index_sequence<N>{});
  }
}  // namespace detail

/// @brief match_result::to_tuple<N>() の out-of-line 定義（detail::match_result_to_tuple を使用）
template <size_t N>
inline auto match_result::to_tuple() const noexcept -> detail::string_view_tuple_t<N> {
  return detail::match_result_to_tuple<N>(*this);
}

/**
 * @struct iterator
 * @brief すべてのマッチ箇所を列挙するための前方イテレータ
 * @tparam UseJIT JIT コンパイルを使用するか
 * @tparam JITFlags コンテキストの JIT コンパイルフラグ
 * @note 構築時または `operator++()` でマッチエラーが発生した場合、`error_state` にエラーを記録して終端状態になる。
 *       記録したエラーは `error()` で取得できる。`err` が nullptr の場合はエラーを記録しない。
 */
template <bool UseJIT, unsigned JITFlags>
struct iterator {
  using iterator_concept  = std::forward_iterator_tag;
  using iterator_category = std::forward_iterator_tag;
  using value_type        = match_result;
  using difference_type   = std::ptrdiff_t;
  using pointer           = match_result const*;
  using reference         = match_result const&;

  context<UseJIT, JITFlags> const*           ctx         = nullptr;
  std::string_view                           target      = {};
  size_t                                     pos         = 0uz;
  unsigned int                               option      = 0;
  bool                                       is_end      = true;
  match_result                               result;
  std::shared_ptr<detail::match_error_state> error_state = nullptr;
  bool                                       has_next     = false;  ///< 直前の成功マッチから継続試行が必要か
  size_t                                     next_offset  = 0uz;    ///< pcre2_next_match() が返した次回開始位置
  unsigned int                               next_options = 0;      ///< pcre2_next_match() が返した追加オプション
  size_t                                     match_number = 0uz;    ///< 同一開始位置のゼロ幅遷移も区別する連番

  iterator() = default;
  iterator(context<UseJIT, JITFlags> const* const c, std::string_view const t, size_t const p, unsigned int const o, bool const end,
           std::shared_ptr<detail::match_error_state> err = nullptr);

  auto error() const noexcept -> std::string_view { return error_state ? error_state->get() : std::string_view{}; }

  auto operator++() -> iterator&;
  auto operator++(int) -> iterator {
    auto tmp = *this;
    ++(*this);
    return tmp;
  }
  auto operator*() const noexcept -> match_result const& { return result; }
  auto operator->() const noexcept -> match_result const* { return &result; }
  auto operator==(iterator const& other) const noexcept -> bool {
    if (is_end && other.is_end) {
      return ctx == other.ctx;
    }
    return is_end == other.is_end && ctx == other.ctx && pos == other.pos && match_number == other.match_number;
  }
};

/**
 * @struct match_range
 * @brief match_result を巡回するための view
 * @tparam UseJIT JIT コンパイルを使用するか
 * @tparam JITFlags コンテキストの JIT コンパイルフラグ
 * @note 初期化時または反復中にマッチエラーが発生すると `error()` にメッセージが設定され、
 *       `operator bool()` は `false` を返し、イテレーションは終端に遷移する。
 *       コピーされた `match_range` およびそのイテレータはエラー状態を共有する。
 */
template <bool UseJIT, unsigned JITFlags = PCRE2_JIT_COMPLETE>
struct match_range : std::ranges::view_interface<match_range<UseJIT, JITFlags>> {
  std::shared_ptr<detail::match_error_state> error_state;
  iterator<UseJIT, JITFlags>                 first;
  iterator<UseJIT, JITFlags>                 last;

  match_range() = default;
  match_range(iterator<UseJIT, JITFlags> f, iterator<UseJIT, JITFlags> l)
      : error_state(f.error_state ? std::move(f.error_state)
                                  : (l.error_state ? std::move(l.error_state) : std::make_shared<detail::match_error_state>())),
        first(std::move(f)),
        last(std::move(l)) {
    first.error_state = error_state;
    if (not last.is_end) {
      last.error_state = error_state;
    }
  }
  match_range(context<UseJIT, JITFlags> const& c, std::string_view const target, unsigned int const option, size_t const start)
      : error_state(std::make_shared<detail::match_error_state>()),
        first(&c, target, start, option, false, error_state),
        last(&c, target, start, option, true) {}
  match_range(match_range const& other)                    = default;
  match_range(match_range&& other) noexcept                = default;
  auto operator=(match_range const& other) -> match_range& = default;
  auto operator=(match_range&& other) noexcept -> match_range& {
    if (this != &other) {
      error_state = std::move(other.error_state);
      first       = std::move(other.first);
      last        = std::move(other.last);
    }
    return *this;
  }

  auto     error() const noexcept -> std::string_view { return error_state ? error_state->get() : std::string_view{}; }
  explicit operator bool() const noexcept { return error().empty(); }

  auto front() const -> match_result { return *begin(); }
  // first は forward_range の複数回反復・const 並行反復の契約を維持するため値コピーで返す
  constexpr auto begin() const noexcept { return first; }
  constexpr auto end() const noexcept { return last; }
};

/**
 * @struct context
 * @brief コンパイル済み正規表現を管理する構造体
 *
 * @tparam UseJIT JIT コンパイルを使用するか（デフォルト true）
 * @tparam JITFlags JIT コンパイルフラグ（デフォルト PCRE2_JIT_COMPLETE）。UseJIT=false 時は無視される。
 */
template <bool UseJIT, unsigned JITFlags>
struct context {
  private:
  std::shared_ptr<pcre2_code> code_owner;
  pcre2_code*                 code      = nullptr;
  pcre2_match_context*        match_ctx = nullptr;  ///< 制限設定用。nullptr は「制限なし」
  /// @brief match context 生成に失敗したか (OOM 時は fail-closed のためラッチする)
  bool match_context_alloc_failed_ = false;
  /// @brief match context に JIT 非対応の heap/depth 制限が設定されたか
  bool has_match_context_limits_ = false;
  /// @brief パターンに JIT 非対応の inline heap/depth 制限が設定されたか
  bool has_pattern_limits_ = false;
  friend struct match_result;

  /// @brief 呼び出し元のオプションを維持しつつ、必要なら JIT を無効化する
  auto effective_match_options(uint32_t const option) const noexcept -> uint32_t {
    if constexpr (not UseJIT) {
      return option | PCRE2_NO_JIT;
    }
    if (has_match_context_limits_ || has_pattern_limits_) {
      return option | PCRE2_NO_JIT;
    }
    return option;
  }

  /// @brief match_ctx が未生成なら生成する（遅延初期化）
  ///
  /// OOM で生成に失敗した場合は失敗をラッチし、以降は nullptr を返して
  /// 制限がサイレントに無視される (fail-open) のを防ぐ。
  auto ensure_match_context() noexcept -> pcre2_match_context* {
    if (match_ctx) {
      return match_ctx;
    }
    if (match_context_alloc_failed_) {
      return nullptr;
    }
    match_ctx = detail::create_match_context();
    if (not match_ctx) {
      match_context_alloc_failed_ = true;
    }
    return match_ctx;
  }

  /// @brief find 呼び出しと一致終了位置取得を差し替え可能な完全一致判定の共通処理
  template <typename FindFn, typename EndPosFn>
  auto dispatch_match(std::string_view const target, unsigned int const option, FindFn&& find_fn, EndPosFn&& end_pos_fn) const -> std::expected<bool, std::string> {
    auto constexpr partial_option_mask = PCRE2_PARTIAL_HARD | PCRE2_PARTIAL_SOFT;
    if ((option & PCRE2_PARTIAL_HARD) != 0) {
      // PARTIAL_HARD では完全一致先行のバックトラックを行わず、partial 付きで最初から検索する
      auto const hard_option = (option | PCRE2_ANCHORED) & ~PCRE2_ENDANCHORED;
      auto const hard_result = find_fn(hard_option);
      if (not hard_result) {
        return std::unexpected{hard_result.error()};
      }
      if (*hard_result > 0 && end_pos_fn() == target.size()) {
        return true;
      }
      if (*hard_result <= 0) {
        return false;
      }
      // 短い完全一致のみ返った場合は、全体を消費する順序付き代替を探すために
      // partial を外して ENDANCHORED で再検索する (HARD と ENDANCHORED は併用不可)
      auto const full_option = (option & ~partial_option_mask) | PCRE2_ANCHORED | PCRE2_ENDANCHORED;
      auto const full_result = find_fn(full_option);
      if (not full_result) {
        return std::unexpected{full_result.error()};
      }
      return *full_result > 0 && end_pos_fn() == target.size();
    }

    auto const exact_option = (option & ~partial_option_mask) | PCRE2_ANCHORED | PCRE2_ENDANCHORED;
    auto const exact_result = find_fn(exact_option);
    if (not exact_result) {
      return std::unexpected{exact_result.error()};
    }
    if (*exact_result > 0) {
      return end_pos_fn() == target.size();
    }
    if ((option & partial_option_mask) == 0) {
      return false;
    }

    // PARTIAL_SOFT: 完全一致がなければ partial 検索で PCRE2 本来の結果を返す
    auto const partial_option = (option | PCRE2_ANCHORED) & ~PCRE2_ENDANCHORED;
    auto const partial_result = find_fn(partial_option);
    if (not partial_result) {
      return std::unexpected{partial_result.error()};
    }
    return *partial_result > 0 && end_pos_fn() == target.size();
  }

  public:
  context() = default;
  /**
   * @brief コンストラクタ：正規表現をコンパイルする
   *
   * コンパイル失敗時は std::abort() する（ランタイム例外なし）。
   * エラーハンドリングが必要な場合は静的ファクトリ `create()` を使用してください。
   *
   * @param src 正規表現パターン文字列
   * @param option PCRE2 コンパイルオプション
   */
  context(std::string_view const src, unsigned int const option = 0) {
    if (auto const res = compile(src, option); not res) {
      detail::consteval_fail(res.error().c_str());
    }
  }
  ~context() {
    release();
    if (match_ctx) {
      pcre2_match_context_free(match_ctx);
    }
  }

  /**
   * @brief 例外を投げないファクトリメソッド
   */
  static auto create(std::string_view const src, unsigned int const option = 0) -> std::expected<context<UseJIT, JITFlags>, std::string> {
    auto ctx = context<UseJIT, JITFlags>{};
    if (auto const res = ctx.compile(src, option); not res) {
      return std::unexpected{res.error()};
    }
    return ctx;
  }

  context(context const&)                    = delete;
  auto operator=(context const&) -> context& = delete;

  context(context&& other) noexcept
      : code_owner(std::move(other.code_owner)),
        code(other.code),
        match_ctx(other.match_ctx),
        match_context_alloc_failed_(other.match_context_alloc_failed_),
        has_match_context_limits_(other.has_match_context_limits_),
        has_pattern_limits_(other.has_pattern_limits_) {
    other.code                        = nullptr;
    other.match_ctx                   = nullptr;
    other.match_context_alloc_failed_ = false;
    other.has_match_context_limits_   = false;
    other.has_pattern_limits_         = false;
  }
  auto operator=(context&& other) noexcept -> context& {
    if (this != &other) {
      release();
      if (match_ctx) {
        pcre2_match_context_free(match_ctx);
      }
      code_owner                        = std::move(other.code_owner);
      code                              = other.code;
      match_ctx                         = other.match_ctx;
      match_context_alloc_failed_       = other.match_context_alloc_failed_;
      has_match_context_limits_         = other.has_match_context_limits_;
      has_pattern_limits_               = other.has_pattern_limits_;
      other.code                        = nullptr;
      other.match_ctx                   = nullptr;
      other.match_context_alloc_failed_ = false;
      other.has_match_context_limits_   = false;
      other.has_pattern_limits_         = false;
    }
    return *this;
  }

  /**
   * @brief コンパイル済みの pcre2_code へのポインタを取得
   */
  auto get_code() const noexcept -> pcre2_code const* { return code; }

  /**
   * @brief 正規表現オブジェクトを解放する
   *
   */
  void release() noexcept {
    code = nullptr;
    code_owner.reset();
    has_pattern_limits_ = false;
  }

  /**
   * @brief 正規表現のコンパイル
   *
   * UseJITフラグが立っている場合はJITコンパイルも行う。
   * JIT コンパイルに失敗した場合 (実行可能メモリ確保拒否・JIT 非対応構文・非 JIT ビルド等) は
   * インタプリタにフォールバックして成功を返す (JIT 有効可否は jit_size() > 0 で確認可能)。
   * @param src 正規表現のパターン文字列
   * @param option コンパイルオプション (PCRE2_UTF, PCRE2_CASELESSなど)
   * @return std::expected<void, std::string> 失敗ならエラーメッセージを返す
   */
  auto compile(std::string_view const src, unsigned int const option = 0) -> std::expected<void, std::string> {
    static_assert(not UseJIT || (JITFlags != 0u && (JITFlags & ~(PCRE2_JIT_COMPLETE | PCRE2_JIT_PARTIAL_SOFT | PCRE2_JIT_PARTIAL_HARD | PCRE2_JIT_INVALID_UTF)) == 0u),
                  "JITFlags must contain only PCRE2_JIT_COMPLETE/PARTIAL_SOFT/PARTIAL_HARD/INVALID_UTF and be non-zero");
    release();

    auto       ec = 0;
    auto       eo = PCRE2_SIZE{};
    auto const c  = pcre2_compile(detail::to_pcre2_sptr(src), src.size(), option, &ec, &eo, nullptr);
    if (not c) {
      auto msg = std::array<PCRE2_UCHAR8, 256uz>{};
      pcre2_get_error_message(ec, msg.data(), msg.size());
      return std::unexpected{"Compile error at offset " + std::to_string(eo) + ": " + reinterpret_cast<char const*>(msg.data())};
    }
    // compile_jit は noexcept だが、所有者を先に設定して以降の例外でも確実に解放する
    this->code_owner = std::shared_ptr<pcre2_code>{c, [](pcre2_code* const owned) noexcept { pcre2_code_free(owned); }};
    this->code       = c;

    if constexpr (UseJIT) {
      // JIT 非対応環境 (Emscripten / W^X / SELinux / macOS hardened runtime 等)、
      // JIT 非対応構文、実行可能メモリ確保失敗 (NOMEMORY) でもインタプリタで
      // 実行できるため、JIT コンパイル失敗時はフォールバックしてコンパイルを成功させる
      std::ignore = detail::compile_jit(c, JITFlags);
    }

    auto       heap_limit      = uint32_t{};
    auto       depth_limit     = uint32_t{};
    auto const has_heap_limit  = pcre2_pattern_info(c, PCRE2_INFO_HEAPLIMIT, &heap_limit) == 0;
    auto const has_depth_limit = pcre2_pattern_info(c, PCRE2_INFO_DEPTHLIMIT, &depth_limit) == 0;
    this->has_pattern_limits_  = has_heap_limit || has_depth_limit;
    return {};
  }

  /**
   * @brief 名前付きキャプチャグループのインデックスを取得する
   *
   * name は NUL 終端されていなくても安全 (内部で NUL 終端バッファにコピーする)
   *
   * @param name キャプチャグループ名
   * @return 見つかった場合はインデックス、見つからない場合は負値
   */
  auto capture_index(std::string_view const name) const noexcept -> int {
    if (not code) {
      return -1;
    }
    return detail::lookup_named_capture(code, name);
  }

  // ================================================================
  // E5: パターン情報クエリ
  // ================================================================

  /// @brief キャプチャグループ数を返す（全体マッチは含まない）
  auto capture_count() const noexcept -> uint32_t {
    if (not code)
      return 0u;
    auto count  = uint32_t{};
    std::ignore = pcre2_pattern_info(code, PCRE2_INFO_CAPTURECOUNT, &count);
    return count;
  }

  /// @brief 名前付きキャプチャグループの一覧を返す（名前、インデックス）のペアのベクター
  auto named_captures() const -> std::vector<std::pair<std::string, int>> {
    if (not code)
      return {};
    auto name_count      = uint32_t{};
    auto name_entry_size = uint32_t{};
    pcre2_pattern_info(code, PCRE2_INFO_NAMECOUNT, &name_count);
    pcre2_pattern_info(code, PCRE2_INFO_NAMEENTRYSIZE, &name_entry_size);
    PCRE2_SPTR name_table = nullptr;
    pcre2_pattern_info(code, PCRE2_INFO_NAMETABLE, &name_table);
    auto result = std::vector<std::pair<std::string, int>>{};
    result.reserve(name_count);
    for (auto i = 0u; i < name_count; ++i) {
      auto const* entry = name_table + i * name_entry_size;
      auto const  idx   = static_cast<int>((static_cast<unsigned>(entry[0]) << 8u) | static_cast<unsigned>(entry[1]));
      // PCRE2 仕様により名称は entry+2 以降に NUL 終端で格納される
      auto const name = std::string{reinterpret_cast<char const*>(entry + 2)};
      result.emplace_back(name, idx);
    }
    return result;
  }

  /// @brief コンパイル済みパターンのバイトサイズを返す
  auto pattern_size() const noexcept -> size_t {
    if (not code)
      return 0uz;
    auto sz     = size_t{};
    std::ignore = pcre2_pattern_info(code, PCRE2_INFO_SIZE, &sz);
    return sz;
  }

  /// @brief JIT コンパイル済みコードのバイトサイズを返す（JIT 無効時は 0）
  auto jit_size() const noexcept -> size_t {
    if (not code)
      return 0uz;
    auto sz     = size_t{};
    std::ignore = pcre2_pattern_info(code, PCRE2_INFO_JITSIZE, &sz);
    return sz;
  }

  /// @brief コンパイル時に有効だったオプションフラグを返す
  auto options() const noexcept -> uint32_t {
    if (not code)
      return 0u;
    auto opts   = uint32_t{};
    std::ignore = pcre2_pattern_info(code, PCRE2_INFO_ALLOPTIONS, &opts);
    return opts;
  }

  // ================================================================
  // E3 / E10: マッチ制限・オフセット制限
  // ================================================================

  /// @brief マッチ再帰回数の上限を設定する（バックトラック制限）
  ///
  /// JIT 実行時もこの制限は尊重される (PCRE2 10.43 以降)
  auto set_match_limit(uint32_t const limit) -> context& {
    if (auto* const mc = ensure_match_context()) {
      pcre2_set_match_limit(mc, limit);
    }
    return *this;
  }

  /// @brief バックトラックスタック深度の上限を設定する
  ///
  /// 注意: depth_limit は JIT で無視される (公式ドキュメント記載) ため、
  /// 設定中は interpreter で実行される
  auto set_depth_limit(uint32_t const limit) -> context& {
    if (auto* const mc = ensure_match_context()) {
      pcre2_set_depth_limit(mc, limit);
      has_match_context_limits_ = true;
    }
    return *this;
  }

  /// @brief ヒープメモリ使用量の上限を設定する（キロバイト単位）
  ///
  /// 注意: heap_limit は JIT で無視される (公式ドキュメント記載) ため、
  /// 設定中は interpreter で実行される
  auto set_heap_limit(uint32_t const limit) -> context& {
    if (auto* const mc = ensure_match_context()) {
      pcre2_set_heap_limit(mc, limit);
      has_match_context_limits_ = true;
    }
    return *this;
  }

  /// @brief マッチ検索のオフセット上限を設定する（バイト単位）
  ///
  /// JIT 実行時もこの制限は尊重される (PCRE2 10.43 以降)
  auto set_offset_limit(size_t const limit) -> context& {
    if (auto* const mc = ensure_match_context()) {
      pcre2_set_offset_limit(mc, static_cast<PCRE2_SIZE>(limit));
    }
    return *this;
  }

  /// @brief set_*_limit で設定した実行時制限をすべて解除し、可能なら JIT 実行へ復帰する
  ///
  /// パターンに埋め込まれた (*LIMIT_MATCH=...) / (*LIMIT_DEPTH=...) / (*LIMIT_HEAP=...) 等の
  /// inline 制限はコンパイル済みコードに焼き込まれているため解除できない。
  /// (*LIMIT_DEPTH=...) / (*LIMIT_HEAP=...) を含む場合は JIT 非対応のため、
  /// clear_limits() 後もインタプリタで実行される。
  /// match context 生成失敗 (OOM) のラッチも解除するため、その後の再試行が可能になる。
  auto clear_limits() noexcept -> context& {
    if (match_ctx) {
      pcre2_match_context_free(match_ctx);
      match_ctx = nullptr;
    }
    has_match_context_limits_   = false;
    match_context_alloc_failed_ = false;
    return *this;
  }

  /**
   * @brief 文字列に対して正規表現を検索し、マッチ結果を低レベルな pcre2_match_data に格納する
   *
   * @param target 検索対象の文字列
   * @param data マッチデータを格納するバッファ
   * @param start 検索開始位置
   * @param option 検索オプション
   * @return std::expected<int, std::string> マッチしたグループ数、マッチしなかった場合は0、エラー（ovector 不足を含む）の場合はエラーメッセージを返す
   */
  auto find(std::string_view const target, pcre2_match_data* const data, size_t const start = 0uz, unsigned int const option = 0) const -> std::expected<int, std::string> {
    if (not code) {
      return std::unexpected{"Not compiled."};
    }
    if (not data) {
      return std::unexpected{"Match data is null."};
    }
    if (start > target.size()) {
      return std::unexpected{"start offset exceeds target size"};
    }
    if (match_context_alloc_failed_) {
      return std::unexpected{"Match context allocation failed."};
    }
    auto const rc = pcre2_match(code, detail::to_pcre2_sptr(target), target.size(), start, effective_match_options(option), data, match_ctx);
    if (rc > 0) {
      return rc;
    }
    if (rc == PCRE2_ERROR_NOMATCH) {
      return 0;
    }
    // rc == 0 は「マッチは成功したが ovector に全キャプチャを収容できなかった」を表す
    return detail::make_match_error(rc);
  }

  /**
   * @brief 文字列に対して正規表現を検索し、マッチ結果をmatch_resultオブジェクトに格納する
   *
   * @param target 検索対象の文字列
   * @param mr マッチ結果を格納するオブジェクト
   * @param start 検索開始位置
   * @param option 検索オプション (PCRE2_NOTEMPTYなど)
   * @return std::expected<int, std::string> マッチしたグループ数、マッチしなかった場合は0、エラー（ovector 不足を含む）の場合はエラーメッセージを返す
   */
  auto find(std::string_view const target, match_result& mr, size_t const start = 0uz, unsigned int const option = 0) const -> std::expected<int, std::string> {
    mr.clear_match();
    if (not code_owner || not code) {
      return std::unexpected{"Not compiled."};
    }
    if (not mr.holder || not mr.holder->data) {
      return std::unexpected{"match_result not initialized."};
    }
    if (mr.holder->code_owner != code_owner || mr.holder->code != code) {
      return std::unexpected{"match_result belongs to a different compiled context."};
    }
    auto const rc = find(target, mr.get_data(), start, option);
    if (rc && *rc > 0) {
      mr.set_match(target);
    }
    return rc;
  }

  /**
   * @brief スレッドローカルなバッファを再利用して検索を行う（マッチ結果はコピーされる）
   */
  auto find(std::string_view const target, use_tls_t const, size_t const start = 0uz, unsigned int const option = 0) const -> std::expected<match_result, std::string> {
    if (not code) {
      return std::unexpected{"Not compiled."};
    }
    auto*      md = detail::get_tls_match_data(code);
    auto const rc = find(target, md, start, option);
    if (not rc) {
      return std::unexpected{rc.error()};
    }
    if (*rc <= 0) {
      return match_result{};
    }
    return match_result{code_owner, md, target};
  }

  /**
   * @brief 文字列に対して正規表現を検索し、最初のマッチ結果を返す
   *
   * @param target 検索対象の文字列
   * @param start 検索開始位置
   * @param option 検索オプション (PCRE2_NOTEMPTYなど)
   * @return std::expected<match_result, std::string> マッチした場合はmatch_result、マッチしなかった場合は空のmatch_result、エラーの場合はエラーメッセージを返す
   */
  auto find(std::string_view const target, size_t const start = 0uz, unsigned int const option = 0) const -> std::expected<match_result, std::string> {
    auto       mr = match_result{*this};
    auto const rc = find(target, mr, start, option);
    if (not rc) {
      return std::unexpected{rc.error()};
    }
    if (*rc <= 0) {
      return match_result{};
    }
    return mr;
  }

  /**
   * @brief 完全一致するかどうかを判定する便利メソッド
   *
   * mr が未初期化の場合は自動で初期化してから検索する。
   * PCRE2_PARTIAL_SOFT 指定時は完全一致を先に試し、失敗した場合だけ
   * ENDANCHORED を外した partial 検索で PCRE2 本来の結果を返す。
   * PCRE2_PARTIAL_HARD 指定時は完全一致先行を行わず、partial 検索を優先する。
   *
   * 注意: PARTIAL_HARD で短い完全一致が返った場合、順序付き代替が全体を消費するか確認するため
   * partial を外して ANCHORED|ENDANCHORED で再検索する。そのため後続ブランチの partial match は
   * 検出されない。厳密な末尾固定 partial 判定が必要な場合は
   * `find(target, 0, PCRE2_ANCHORED | PCRE2_PARTIAL_HARD)` を直接使用する。
   *
   * @param target 判定対象の文字列
   * @param mr マッチ結果を格納するオブジェクト（未初期化でも可）
   * @param option マッチオプション
   * @return std::expected<bool, std::string> 完全一致する場合はtrue、それ以外はfalse
   */
  auto match(std::string_view const target, match_result& mr, unsigned int const option = 0) const -> std::expected<bool, std::string> {
    if (not mr.holder || not mr.holder->data) {
      mr = match_result{*this};
    }
    auto const run_find = [&](unsigned int const opt) { return find(target, mr, 0uz, opt); };
    auto const end_pos  = [&]() noexcept -> size_t { return mr.end_pos(); };
    return dispatch_match(target, option, run_find, end_pos);
  }

  /**
   * @brief 文字列置換
   *
   * 途中のマッチエラー時は部分結果を返さず `std::unexpected` を返す。
   *
   * @param target 置換対象の文字列
   * @param replacement 置換後の文字列
   * @param option 置換オプション
   * @return std::expected<std::string, std::string> 置換後の文字列またはエラー
   */
  auto replace(std::string_view const target, std::string_view const replacement, unsigned int const option = PCRE2_SUBSTITUTE_GLOBAL) const -> std::expected<std::string, std::string> {
    if (not code) {
      return std::unexpected{"Not compiled."};
    }
    if (match_context_alloc_failed_) {
      return std::unexpected{"Match context allocation failed."};
    }
    auto outlen                        = target.size() + (target.size() / 5uz) + replacement.size() + 256uz;
    auto constexpr overflow_retry_flag = PCRE2_SUBSTITUTE_OVERFLOW_LENGTH;
    auto const substitute_option       = effective_match_options(option | overflow_retry_flag);

    auto run_substitute = [&](char* const data, size_t const capacity, size_t& out_len) -> int {
      out_len = capacity;
      return pcre2_substitute(code, detail::to_pcre2_sptr(target), target.size(), 0uz, substitute_option, nullptr, match_ctx, detail::to_pcre2_sptr(replacement),
                              replacement.size(), reinterpret_cast<PCRE2_UCHAR8*>(data), &out_len);
    };

    auto buffer    = std::string{};
    auto blen      = outlen;
    auto fail_code = 0;
#if defined(__cpp_lib_string_resize_and_overwrite) && __cpp_lib_string_resize_and_overwrite >= 202110L
    // resize_and_overwrite でバッファをゼロ初期化せず pcre2_substitute に直接書かせる
    buffer.resize_and_overwrite(outlen, [&](char* const data, size_t const capacity) -> size_t {
      auto const rc = run_substitute(data, capacity, blen);
      if (rc >= 0) {
        fail_code = 0;
        return blen;
      }
      fail_code = rc;
      return 0uz;
    });
    if (fail_code == 0) {
      return buffer;
    }
    // バッファが足りない場合は必要なサイズをもとに再試行
    if (fail_code == PCRE2_ERROR_NOMEMORY) {
      buffer.resize_and_overwrite(blen, [&](char* const data, size_t const capacity) -> size_t {
        auto const rc2 = run_substitute(data, capacity, blen);
        if (rc2 >= 0) {
          fail_code = 0;
          return blen;
        }
        fail_code = rc2;
        return 0uz;
      });
      if (fail_code == 0) {
        return buffer;
      }
    }
#else
    buffer.assign(outlen, '\0');
    auto const rc = run_substitute(buffer.data(), outlen, blen);
    if (rc >= 0) {
      buffer.resize(blen);
      return buffer;
    }
    fail_code = rc;
    if (fail_code == PCRE2_ERROR_NOMEMORY) {
      buffer.resize(blen);
      auto const rc2 = run_substitute(buffer.data(), blen, blen);
      if (rc2 >= 0) {
        buffer.resize(blen);
        return buffer;
      }
      fail_code = rc2;
    }
#endif
    auto err_msg = std::array<PCRE2_UCHAR8, 256uz>{};
    pcre2_get_error_message(fail_code, err_msg.data(), err_msg.size());
    return std::unexpected{"Substitute error (code " + std::to_string(fail_code) + "): " + reinterpret_cast<char const*>(err_msg.data())};
  }

  /**
   * @brief ラムダ式を用いた動的置換 (C7: expected 統一版)
   *
   * 途中のマッチ・イテレーションエラー時は、それまでに処理したマッチ分も含めて
   * 全体を `std::unexpected` として返し、部分的な置換結果は返さない。
   * エラー発生前のマッチについては callback が既に呼ばれている場合があるが、その結果は破棄される。
   *
   * @param target 対象文字列
   * @param callback マッチ結果を受け取り置換後の文字列を返す関数
   * @return std::expected<std::string, std::string> 置換後の文字列またはエラー
   */
  template <typename F>
    requires std::invocable<F, match_result const&>
  auto replace(std::string_view const target, F&& callback) const -> std::expected<std::string, std::string> {
    if (not code) {
      return std::unexpected{"Not compiled."};
    }
    auto result = std::string{};
    result.reserve(target.size() + (target.size() / 5uz) + 256uz);

    auto append_pos                    = 0uz;
    auto search_pos                    = 0uz;
    auto constexpr application_options = 0u;
    auto iteration_options             = 0u;
    auto mr                            = match_result{*this};
    while (true) {
      auto const rc = find(target, mr, search_pos, application_options | iteration_options);
      if (not rc) {
        return std::unexpected{rc.error()};
      }
      if (*rc <= 0) {
        break;
      }
      auto const start = mr.start_pos();
      auto const end   = mr.end_pos();
      if (not detail::valid_match_offsets(append_pos, start, end, target.size())) {
        return std::unexpected{"Replace error: invalid match offsets (e.g. \\K inside lookaround)"};
      }
      auto       next_pos     = PCRE2_SIZE{};
      auto       next_options = uint32_t{};
      auto const next_state   = detail::next_match(mr.get_data(), next_pos, next_options);
      if (not next_state) {
        return std::unexpected{next_state.error()};
      }
      result.append(target.substr(append_pos, start - append_pos));
      result.append(callback(mr));
      append_pos = end;
      if (not *next_state) {
        break;
      }
      search_pos        = static_cast<size_t>(next_pos);
      iteration_options = next_options;
    }
    if (append_pos < target.size()) {
      result.append(target.substr(append_pos));
    }
    return result;
  }

  /**
   * @brief ラムダ式を用いた動的置換（互換エイリアス）
   *
   * `replace(target, callback)` に委譲する。戻り値は `replace()` と同じく `std::expected` で、
   * エラー時は部分結果を返さず `std::unexpected` を返す。
   *
   * @param target 対象文字列
   * @param callback マッチ結果を受け取り置換後の文字列を返す関数
   * @return std::expected<std::string, std::string> 置換後の文字列またはエラー
   */
  template <typename F>
    requires std::invocable<F, match_result const&>
  auto replace_unchecked(std::string_view const target, F&& callback) const -> std::expected<std::string, std::string> {
    return replace(target, std::forward<F>(callback));
  }

  /**
   * @brief 全てのマッチ箇所をイテレートするためのrangeを返す
   *
   * @param target 検索対象の文字列
   * @param option 検索オプション (PCRE2_NOTBOL 等)
   * @param start 検索開始バイト位置（デフォルト 0）
   * @return match_range<UseJIT, JITFlags>
   */
  auto find_all(std::string_view const target, unsigned int const option = 0, size_t const start = 0uz) const -> match_range<UseJIT, JITFlags> {
    return match_range<UseJIT, JITFlags>{*this, target, option, start};
  }

  /**
   * @brief 正規表現を区切り文字列として文字列を分割する
   *
   * @param target 分割対象の文字列
   * @param option 検索オプション (PCRE2_CASELESS 等)
   * @return std::expected<std::vector<std::string_view>, std::string> 分割結果。区切りがなければ target 全体が 1 要素
   */
  auto split(std::string_view const target, unsigned int const option = 0) const -> std::expected<std::vector<std::string_view>, std::string> {
    if (not code) {
      return std::unexpected{"Not compiled."};
    }
    auto* const md = detail::get_tls_match_data(code);
    if (not md) {
      return std::unexpected{"Match data allocation failed."};
    }

    auto res                           = std::vector<std::string_view>{};
    auto last                          = 0uz;
    auto search_pos                    = 0uz;
    auto const application_option      = option;
    auto iteration_options             = 0u;
    while (true) {
      auto const rc = find(target, md, search_pos, application_option | iteration_options);
      if (not rc) {
        return std::unexpected{rc.error()};
      }
      if (*rc <= 0) {
        break;
      }
      auto const* const ovector = pcre2_get_ovector_pointer(md);
      if (not ovector) {
        return std::unexpected{"Split error: malformed match data ovector"};
      }
      auto const start = ovector[0];
      auto const end   = ovector[1];
      if (not detail::valid_match_offsets(last, start, end, target.size())) {
        return std::unexpected{"Split error: invalid match offsets (e.g. \\K inside lookaround)"};
      }
      res.push_back(target.substr(last, start - last));
      last = end;

      auto       next_pos     = PCRE2_SIZE{};
      auto       next_options = uint32_t{};
      auto const next_state   = detail::next_match(md, next_pos, next_options);
      if (not next_state) {
        return std::unexpected{next_state.error()};
      }
      if (not *next_state) {
        break;
      }
      search_pos        = static_cast<size_t>(next_pos);
      iteration_options = next_options;
    }
    res.push_back(target.substr(last));
    return res;
  }

  /**
   * @brief 完全一致するかどうかを判定する便利メソッド（match_result 不要版）
   *
   * @param target 判定対象の文字列
   * @param option マッチオプション
   * @return std::expected<bool, std::string> 完全一致する場合はtrue
   */
  auto match(std::string_view const target, unsigned int const option = 0) const -> std::expected<bool, std::string> {
    if (not code) {
      return std::unexpected{"Not compiled."};
    }
    auto* const md = detail::get_tls_match_data(code);
    if (not md) {
      return std::unexpected{"Match data allocation failed."};
    }
    auto const run_find = [&](unsigned int const opt) { return find(target, md, 0uz, opt); };
    auto const end_pos  = [&]() noexcept -> size_t {
      auto const* const ovector = pcre2_get_ovector_pointer(md);
      return ovector ? ovector[1] : 0uz;
    };
    return dispatch_match(target, option, run_find, end_pos);
  }

#if PCREPP_HAS_GENERATOR
  /**
   * @brief split() の lazy view 版（C++23 std::generator を使用）
   *
   * vector を確保せず、大量分割時に省メモリ。
   * @param target 分割対象の文字列
   * @param option 検索オプション
   */
  auto split_view(std::string_view const target, unsigned int const option = 0) const -> std::generator<std::expected<std::string_view, std::string>> {
    auto last = 0uz;
    auto range = find_all(target, option);
    for (auto& mr : range) {
      auto const start = mr.start_pos();
      auto const end   = mr.end_pos();
      if (not detail::valid_match_offsets(last, start, end, target.size())) {
        co_yield std::unexpected{std::string{"Split error: invalid match offsets (e.g. \\K inside lookaround)"}};
        co_return;
      }
      co_yield std::expected<std::string_view, std::string>{target.substr(last, start - last)};
      last = end;
    }
    if (not range) {
      co_yield std::unexpected{std::string{range.error()}};
      co_return;
    }
    co_yield std::expected<std::string_view, std::string>{target.substr(last)};
  }
#endif
};

/**
 * @brief NTTP パターンのキャプチャグループ数を取得する constexpr 変数
 *
 * パターンのキャプチャグループ数に +1 したもの（全体マッチ分を含む）
 *
 * @tparam Pattern NTTP として指定された正規表現パターン
 */
template <fixed_string Pattern>
inline constexpr auto nttp_group_count_v = detail::count_capture_groups(Pattern.view()) + 1uz;

/**
 * @brief NTTP 版 find の戻り値オブジェクト
 *
 * bool 変換・構造化束縛・`get<index>()`・`get<"name">()` をサポートします。
 *
 * @tparam Pattern NTTP として指定された正規表現パターン
 * @tparam UseJIT JIT コンパイルを使用するか
 */
template <fixed_string Pattern, bool UseJIT = true>
struct nttp_match_result {
  bool                                                      matched = false;
  std::array<std::string_view, nttp_group_count_v<Pattern>> groups{};

  explicit operator bool() const noexcept { return matched; }

  template <size_t Index>
  auto get() const noexcept {
    static_assert(Index < (nttp_group_count_v<Pattern> + 1uz));
    if constexpr (Index == 0uz) {
      return matched;
    } else {
      return groups[Index - 1uz];
    }
  }

  template <fixed_string Name>
  auto get() const -> std::string_view;
};

/**
 * @brief NTTP 版 find の戻り値型エイリアス
 */
template <fixed_string Pattern, bool UseJIT = true>
using nttp_find_result_t = nttp_match_result<Pattern, UseJIT>;

namespace detail {
  template <fixed_string Pattern, bool UseJIT, size_t... Is>
  auto make_nttp_result_raw_impl(pcre2_match_data* const md, std::string_view const target, std::index_sequence<Is...>) -> nttp_find_result_t<Pattern, UseJIT> {
    auto const* ovector  = pcre2_get_ovector_pointer(md);
    auto const  count    = static_cast<size_t>(pcre2_get_ovector_count(md));
    auto const  get_view = [&](size_t const i) -> std::string_view { return checked_ovector_view(ovector, count, i, target); };
    return {.matched = true, .groups = {get_view(Is)...}};
  }

  template <fixed_string Pattern, bool UseJIT>
  auto make_nttp_result_raw(pcre2_match_data* const md, std::string_view const target, size_t const runtime_capture_count) -> std::expected<nttp_find_result_t<Pattern, UseJIT>, std::string> {
    auto constexpr compile_time_groups = nttp_group_count_v<Pattern>;
    if (runtime_capture_count != compile_time_groups - 1uz) {
      return std::unexpected{"NTTP find: compile-time capture count " + std::to_string(compile_time_groups - 1uz) + " differs from runtime capture count " + std::to_string(runtime_capture_count)};
    }
    if (not md) {
      return std::unexpected{"NTTP find: match data is null"};
    }
    auto const* ovector       = pcre2_get_ovector_pointer(md);
    auto const  ovector_count = static_cast<size_t>(pcre2_get_ovector_count(md));
    if (not ovector || ovector_count < compile_time_groups) {
      return std::unexpected{"NTTP find: match data ovector is too small for runtime capture count"};
    }
    return make_nttp_result_raw_impl<Pattern, UseJIT>(md, target, std::make_index_sequence<nttp_group_count_v<Pattern>>{});
  }

  /**
   * @brief NTTP パターンに対応するコンパイル済み context への参照を返す
   *
   * パターンをキーにプロセス内で 1 度だけコンパイルし、その後は同じ static
   * インスタンスを共有する。コンパイル失敗時は `std::unexpected` を返す
   * （ランタイム例外なし）。
   * `find<Pattern>` / `find_all<Pattern>` / `nttp_match_result::get<Name>` /
   * `nttp_regex<Pattern>::match` から共通利用される。
   */
  /**
   * @brief パターン文字列に非 ASCII 文字が含まれていれば PCRE2_UTF を返す。
   *
   * NTTP 版 (`get_nttp_context`) と Runtime 版 (`context_create_utf`) で
   * 「非 ASCII パターン → 自動的に PCRE2_UTF を付与」というポリシーを
   * 統一するためのヘルパ。`constexpr` なので NTTP の `compile_opt` 計算にも使える。
   */
  inline constexpr auto auto_utf_options(std::string_view const pattern) noexcept -> unsigned int {
    for (auto const c : pattern) {
      if (static_cast<unsigned char>(c) > 0x7F) {
        return PCRE2_UTF;
      }
    }
    return 0;
  }

  /**
   * @brief NTTP コンパイル済み context をキャッシュから取得する
   *
   * 同一 `(Pattern, UseJIT, JITFlags)` につき 1 度だけコンパイルし、結果を共有する。
   * コンパイル失敗時は `std::unexpected` を返す（ランタイム例外なし）。
   * `get_nttp_context` は同じ実装への互換エイリアス。
   */
  template <fixed_string Pattern, bool UseJIT = true, unsigned JITFlags = PCRE2_JIT_COMPLETE>
  inline auto try_get_nttp_context() -> std::expected<context<UseJIT, JITFlags> const*, std::string> {
    static auto const ctx_res = context<UseJIT, JITFlags>::create(Pattern.view(), auto_utf_options(Pattern.view()));
    if (not ctx_res) {
      return std::unexpected{ctx_res.error()};
    }
    return &(*ctx_res);
  }

  /// @copydoc try_get_nttp_context
  template <fixed_string Pattern, bool UseJIT = true, unsigned JITFlags = PCRE2_JIT_COMPLETE>
  inline auto get_nttp_context() -> std::expected<context<UseJIT, JITFlags> const*, std::string> {
    return try_get_nttp_context<Pattern, UseJIT, JITFlags>();
  }

  /**
   * @brief NTTP 置換文字列のトークン種別
   */
  struct nttp_repl_token {
    enum class kind_t : unsigned char { literal, capture_number, capture_name };
    kind_t           kind;
    size_t           number;  ///< capture_number 用 (capture_name では未使用)
    std::string_view text;    ///< literal 用テキスト / capture_name 用の名前
  };

  /**
   * @brief 置換文字列を走査し、トークンごとに visit(kind, number, text) を呼ぶ
   *
   * 対応構文 (pcre2_substitute の標準サブセット):
   * - `$$`            : リテラル `$`
   * - `$n` / `$nn...` : 数字列を貪欲に読む (PCRE2 と同じ挙動)
   * - `${n}`          : 波括弧形式の番号
   * - `${name}` / `$name` : 名前付きキャプチャ ([A-Za-z0-9_]+)
   *
   * 上記以外 (`$` で終端、空の `${}`、閉じ波括弧なし等) は false を返す。
   * 呼び出し側は false の場合ランタイム経路 (pcre2_substitute) にフォールバックする。
   */
  template <typename Visit>
  constexpr auto for_each_nttp_repl_token(std::string_view const repl, Visit&& visit) -> bool {
    auto constexpr is_digit     = [](char const c) { return c >= '0' && c <= '9'; };
    auto constexpr is_name_char = [](char const c) {
      auto const u = static_cast<unsigned char>(c);
      return (u >= 'a' && u <= 'z') || (u >= 'A' && u <= 'Z') || (u >= '0' && u <= '9') || u == '_';
    };

    auto i = 0uz;
    while (true) {
      // 次の '$' までをリテラルトークンとして吐く
      auto j = i;
      while (j < repl.size() && repl[j] != '$') {
        ++j;
      }
      if (j > i) {
        visit(nttp_repl_token::kind_t::literal, 0uz, repl.substr(i, j - i));
      }
      if (j >= repl.size()) {
        return true;
      }

      // repl[j] == '$'
      if (j + 1uz >= repl.size()) {
        return false;  // 末尾の単独 '$' (PCRE2 はエラー)
      }
      if (repl[j + 1uz] == '$') {
        visit(nttp_repl_token::kind_t::literal, 0uz, repl.substr(j, 1uz));  // "$$"
        i = j + 2uz;
        continue;
      }
      if (repl[j + 1uz] == '{') {
        auto const close = repl.find('}', j + 2uz);
        if (close == std::string_view::npos || close == j + 2uz) {
          return false;  // 閉じ括弧なし / 空 {}
        }
        auto const content    = repl.substr(j + 2uz, close - (j + 2uz));
        auto       number     = 0uz;
        auto const all_digits = [&] {
          for (auto const c : content) {
            if (not is_digit(c)) {
              return false;
            }
          }
          return true;
        }();
        if (all_digits) {
          for (auto const c : content) {
            auto const digit = static_cast<size_t>(c - '0');
            if (number > (std::numeric_limits<size_t>::max() - digit) / 10uz) {
              return false;
            }
            number = number * 10uz + digit;
          }
          visit(nttp_repl_token::kind_t::capture_number, number, {});
        } else {
          visit(nttp_repl_token::kind_t::capture_name, 0uz, content);
        }
        i = close + 1uz;
        continue;
      }
      if (is_digit(repl[j + 1uz])) {
        auto number = 0uz;
        auto k      = j + 1uz;
        while (k < repl.size() && is_digit(repl[k])) {
          auto const digit = static_cast<size_t>(repl[k] - '0');
          if (number > (std::numeric_limits<size_t>::max() - digit) / 10uz) {
            return false;
          }
          number = number * 10uz + digit;
          ++k;
        }
        visit(nttp_repl_token::kind_t::capture_number, number, {});
        i = k;
        continue;
      }
      if (is_name_char(repl[j + 1uz])) {
        auto k = j + 1uz;
        while (k < repl.size() && is_name_char(repl[k])) {
          ++k;
        }
        visit(nttp_repl_token::kind_t::capture_name, 0uz, repl.substr(j + 1uz, k - (j + 1uz)));
        i = k;
        continue;
      }
      return false;  // '$' + 記号等 (PCRE2 は invalid replacement エラー)
    }
  }

  /**
   * @brief NTTP 置換文字列の静的解析結果
   */
  template <fixed_string Replacement>
  struct nttp_repl_scan {
    static constexpr auto repl = Replacement.view();

    /// @brief トークン数 / 参照最大キャプチャ番号 / 解析可否
    static constexpr auto summary = [] {
      auto       count   = 0uz;
      auto       max_ref = 0uz;
      auto       names   = 0uz;
      auto const ok      = for_each_nttp_repl_token(repl, [&](nttp_repl_token::kind_t const kind, size_t const number, std::string_view const) {
        ++count;
        if (kind == nttp_repl_token::kind_t::capture_number && number > max_ref) {
          max_ref = number;
        }
        if (kind == nttp_repl_token::kind_t::capture_name) {
          ++names;
        }
      });
      struct result_t {
        bool   ok;
        size_t count;
        size_t max_ref;
        size_t names;
      };
      return result_t{ok, count, max_ref, names};
    }();

    /// @brief コンパイル時に確定したトークン配列を構築する (ok のときのみ呼んでよい)
    ///
    /// 静的データメンバではなく関数にしているのは、クラステンプレートの
    /// 静的メンバ初期化子はクラス実体化時に評価されるため。解析不能パターン
    /// (summary.ok == false、要素数 0 の std::array) では operator[] が
    /// constexpr 不適合になるのを避ける意図がある。
    static constexpr auto build_tokens() {
      std::array<nttp_repl_token, summary.ok ? summary.count : 0uz> arr{};
      auto                                                          w = 0uz;
      for_each_nttp_repl_token(repl, [&](nttp_repl_token::kind_t const kind, size_t const number, std::string_view const text) {
        if (w < arr.size()) {
          arr[w++] = nttp_repl_token{kind, number, text};
        }
      });
      return arr;
    }
  };

}  // namespace detail

/**
 * @brief nttp_match_result::get<Name>() の実装 (get_nttp_context 利用)
 */
template <fixed_string Pattern, bool UseJIT>
template <fixed_string Name>
auto nttp_match_result<Pattern, UseJIT>::get() const -> std::string_view {
  if (not matched) {
    return {};
  }
  auto ctx_res = detail::get_nttp_context<Pattern, UseJIT>();
  if (not ctx_res) {
    return {};
  }
  auto const  index = (*ctx_res)->capture_index(Name.view());
  if (index < 0) {
    return {};
  }
  auto const uindex = static_cast<size_t>(index);
  if (uindex >= groups.size()) {
    return {};
  }
  return groups[uindex];
}

/**
 * @brief nttp_match_result を構造化束縛可能にする get（tuple-like プロトコル）
 */
template <size_t Index, fixed_string Pattern, bool UseJIT>
auto get(nttp_match_result<Pattern, UseJIT> const& result) noexcept {
  static_assert(Index < (nttp_group_count_v<Pattern> + 1uz));
  return result.template get<Index>();
}

/**
 * @brief NTTP 版 find：正規表現をテンプレート引数で指定する検索 (C7: expected 版)
 *
 * 与えられたパターンで最初のマッチを検索し、結果を expected で返します。
 * パターンコンパイルやマッチ実行で失敗した場合は std::unexpected を返します。
 */
template <fixed_string Pattern, bool UseJIT = true>
auto find(std::string_view const target, size_t const start = 0uz, unsigned int const option = 0) -> std::expected<nttp_find_result_t<Pattern, UseJIT>, std::string> {
  // コンパイルとキャプチャ数検証は初回のみ行い、以降の呼び出しでは再チェックしない
  static auto const validated_ctx = []() -> std::expected<context<UseJIT> const*, std::string> {
    // コンパイルエラーを例外ではなく unexpected として返す
    auto ctx_res = detail::try_get_nttp_context<Pattern, UseJIT>();
    if (not ctx_res) {
      return std::unexpected{ctx_res.error()};
    }
    auto const* const ctx_ptr               = *ctx_res;
    auto const        runtime_capture_count = static_cast<size_t>(ctx_ptr->capture_count());
    if (runtime_capture_count != nttp_group_count_v<Pattern> - 1uz) {
      return std::unexpected{"NTTP find: compile-time capture count " + std::to_string(nttp_group_count_v<Pattern> - 1uz) + " differs from runtime capture count " +
                             std::to_string(runtime_capture_count)};
    }
    return ctx_ptr;
  }();
  if (not validated_ctx) {
    return std::unexpected{validated_ctx.error()};
  }
  auto const* const  ctx_ptr             = *validated_ctx;
  auto constexpr     capture_count       = static_cast<uint32_t>(nttp_group_count_v<Pattern> - 1uz);
  auto* const        md                  = detail::get_tls_match_data(ctx_ptr->get_code(), capture_count);
  auto const         res                 = ctx_ptr->find(target, md, start, option);
  if (not res) {
    return std::unexpected{res.error()};
  }
  if (*res <= 0) {
    return nttp_find_result_t<Pattern, UseJIT>{};
  }
  return detail::make_nttp_result_raw<Pattern, UseJIT>(md, target, static_cast<size_t>(capture_count));
}

/**
 * @brief NTTP 版 find（互換エイリアス）
 *
 * `find<Pattern>()` に委譲する。戻り値は `find()` と同じく `std::expected`。
 */
template <fixed_string Pattern, bool UseJIT = true>
auto find_unchecked(std::string_view const target, size_t const start = 0uz, unsigned int const option = 0) -> std::expected<nttp_find_result_t<Pattern, UseJIT>, std::string> {
  return find<Pattern, UseJIT>(target, start, option);
}

/**
 * @brief NTTP 版 find_all：正規表現をテンプレート引数で指定する全マッチ検索
 *
 * @return `std::expected<match_range<UseJIT, PCRE2_JIT_COMPLETE>, std::string>`。`*result` を反復すると各要素は `match_result`（`get(index|name)` で参照）。
 * @note コンパイル/初期化エラーは `std::unexpected` を返す。反復中のマッチエラーは range が false になり `range.error()` で取得する。
 */
template <fixed_string Pattern, bool UseJIT = true>
auto find_all(std::string_view const target, unsigned int const option = 0, size_t const start = 0uz)
  -> std::expected<match_range<UseJIT, PCRE2_JIT_COMPLETE>, std::string> {
  auto ctx_res = detail::get_nttp_context<Pattern, UseJIT>();
  if (not ctx_res) {
    return std::unexpected{ctx_res.error()};
  }
  return (*ctx_res)->find_all(target, option, start);
}

/**
 * @brief NTTP 版 replace：正規表現をテンプレート引数で指定する文字列置換
 *
 * パターンは `detail::get_nttp_context` によりプロセス内で 1 度だけコンパイルされる。
 * 置換構文 ($1, ${name}, \U...\E 等) は pcre2_substitute に準拠する。
 * 途中のマッチエラー時は部分結果を返さず `std::unexpected` を返す。
 *
 * ```cpp
 * auto res = pcrepp::replace<R"((?<key>\w+)=(?<value>\d+))">("a=1 b=2", "$2:$1");
 * // res == "1:a 2:b"
 * ```
 */
template <fixed_string Pattern, bool UseJIT = true>
auto replace(std::string_view const target, std::string_view const replacement, unsigned int const option = PCRE2_SUBSTITUTE_GLOBAL) -> std::expected<std::string, std::string> {
  auto ctx_res = detail::try_get_nttp_context<Pattern, UseJIT>();
  if (not ctx_res) {
    return std::unexpected{ctx_res.error()};
  }
  return (*ctx_res)->replace(target, replacement, option);
}

/**
 * @brief NTTP 版 replace：コールバックで動的に置換文字列を生成する
 *
 * 途中のマッチエラー時は部分結果を返さず `std::unexpected` を返す
 * （`context::replace(target, callback)` と同じ契約）。
 */
template <fixed_string Pattern, bool UseJIT = true, typename F>
  requires std::invocable<F, match_result const&>
auto replace(std::string_view const target, F&& callback) -> std::expected<std::string, std::string> {
  auto ctx_res = detail::try_get_nttp_context<Pattern, UseJIT>();
  if (not ctx_res) {
    return std::unexpected{ctx_res.error()};
  }
  return (*ctx_res)->replace(target, std::forward<F>(callback));
}

/**
 * @brief NTTP 版 replace（互換エイリアス）
 *
 * `replace<Pattern>()` に委譲する。戻り値は `replace()` と同じく `std::expected`。
 */
template <fixed_string Pattern, bool UseJIT = true>
auto replace_unchecked(std::string_view const target, std::string_view const replacement, unsigned int const option = PCRE2_SUBSTITUTE_GLOBAL) -> std::expected<std::string, std::string> {
  return replace<Pattern, UseJIT>(target, replacement, option);
}

/**
 * @brief NTTP 版 callback replace（互換エイリアス）
 *
 * `replace<Pattern>()` に委譲する。戻り値は `replace()` と同じく `std::expected`。
 */
template <fixed_string Pattern, bool UseJIT = true, typename F>
  requires std::invocable<F, match_result const&>
auto replace_unchecked(std::string_view const target, F&& callback) -> std::expected<std::string, std::string> {
  return replace<Pattern, UseJIT>(target, std::forward<F>(callback));
}

/**
 * @brief NTTP 版 replace：パターンと置換文字列の両方をテンプレート引数で指定する高速版
 *
 * 置換文字列を constexpr でトークン化し、pcre2_substitute を介さず
 * ovector から直接 emit することで置換時の `$` 再解析コストを排除する。
 *
 * 対応する置換構文: `$$`, `$n`, `${n}`, `${name}`, `$name`
 * (PCRE2_SUBSTITUTE_EXTENDED の `\U...\E` 等は非対応)
 *
 * 静的解析で処理できない場合 (対応外構文・存在しないキャプチャ参照) は、
 * エラー挙動を含めて PCRE2 と同一の結果を得るため既存のランタイム経路
 * (`replace<Pattern>(target, replacement)`) に自動フォールバックする。
 * 途中のマッチエラー時は部分結果を返さず `std::unexpected` を返す。
 *
 * ```cpp
 * auto res = pcrepp::replace<R"((\w+):(\d+))", "$1=$2">("age:30");
 * // res == "age=30"
 * ```
 */
template <fixed_string Pattern, fixed_string Replacement, bool UseJIT = true>
auto replace(std::string_view const target, unsigned int const option = PCRE2_SUBSTITUTE_GLOBAL) -> std::expected<std::string, std::string> {
  namespace dr = detail;
  using scan_t = dr::nttp_repl_scan<Replacement>;

  // 静的解析失敗・存在しないキャプチャ参照の場合はランタイム経路へ委譲
  if constexpr (not scan_t::summary.ok || scan_t::summary.max_ref > detail::count_capture_groups(Pattern.view())) {
    return replace<Pattern, UseJIT>(target, Replacement.view(), option);
  } else {
    // 高速パスでは PCRE2_SUBSTITUTE_GLOBAL のみ対応。
    // 他フラグ (PCRE2_SUBSTITUTE_EXTENDED 等) 指定時はランタイム経路へフォールバック。
    if ((option & ~static_cast<unsigned int>(PCRE2_SUBSTITUTE_GLOBAL)) != 0u) {
      return replace<Pattern, UseJIT>(target, Replacement.view(), option);
    }
    auto const is_global = (option & PCRE2_SUBSTITUTE_GLOBAL) != 0u;

    auto ctx_res = detail::try_get_nttp_context<Pattern, UseJIT>();
    if (not ctx_res) {
      return std::unexpected{ctx_res.error()};
    }
    auto const* ctx_ptr = *ctx_res;
    auto const  runtime_capture_count         = static_cast<size_t>(ctx_ptr->capture_count());
    auto constexpr compile_time_capture_count = detail::count_capture_groups(Pattern.view());
    if (runtime_capture_count != compile_time_capture_count) {
      return replace<Pattern, UseJIT>(target, Replacement.view(), option);
    }

    // 名前付きキャプチャを番号に解決 (プロセス内で 1 回)。失敗時はランタイム経路へ委譲。
    static auto const plan = [&] {
      struct plan_t {
        std::array<dr::nttp_repl_token, scan_t::summary.count> tokens{};
        bool                                                   valid = true;
      };
      auto p   = plan_t{};
      p.tokens = scan_t::build_tokens();
      p.valid  = static_cast<size_t>(ctx_ptr->capture_count()) == compile_time_capture_count;
      for (auto& tk : p.tokens) {
        if (tk.kind == dr::nttp_repl_token::kind_t::capture_name) {
          auto const ix = ctx_ptr->capture_index(tk.text);
          if (ix < 0 || static_cast<size_t>(ix) > static_cast<size_t>(ctx_ptr->capture_count())) {
            p.valid = false;
            break;
          }
          tk.kind   = dr::nttp_repl_token::kind_t::capture_number;
          tk.number = static_cast<size_t>(ix);
          continue;
        }
        if (tk.kind == dr::nttp_repl_token::kind_t::capture_number && tk.number > static_cast<size_t>(ctx_ptr->capture_count())) {
          p.valid = false;
          break;
        }
      }
      return p;
    }();
    if (not plan.valid) {
      return replace<Pattern, UseJIT>(target, Replacement.view(), option);
    }

    auto out = std::string{};
    out.reserve(target.size() + target.size() / 4uz + 64uz);

    auto append_pos                    = 0uz;
    auto search_pos                    = 0uz;
    auto constexpr application_options = 0u;
    auto  iteration_options            = 0u;
    auto* md                           = detail::get_tls_match_data(ctx_ptr->get_code());
    if (not md || not pcre2_get_ovector_pointer(md) || static_cast<size_t>(pcre2_get_ovector_count(md)) <= runtime_capture_count) {
      return replace<Pattern, UseJIT>(target, Replacement.view(), option);
    }
    while (true) {
      auto const rc = ctx_ptr->find(target, md, search_pos, application_options | iteration_options);
      if (not rc) {
        return std::unexpected{rc.error()};
      }
      if (*rc <= 0) {
        break;
      }
      auto const* ov            = pcre2_get_ovector_pointer(md);
      auto const  ovector_count = static_cast<size_t>(pcre2_get_ovector_count(md));
      if (not ov || ovector_count <= runtime_capture_count) {
        return std::unexpected{"NTTP replace: malformed live match data ovector"};
      }
      auto const start = ov[0];
      auto const end   = ov[1];
      if (not detail::valid_match_offsets(append_pos, start, end, target.size())) {
        return std::unexpected{"NTTP replace: malformed live whole-match offsets"};
      }
      out.append(target.substr(append_pos, start - append_pos));
      for (auto const& tk : plan.tokens) {
        if (tk.kind == dr::nttp_repl_token::kind_t::literal) {
          out.append(tk.text);
          continue;
        }
        if (tk.number >= ovector_count || tk.number > runtime_capture_count) {
          return std::unexpected{"NTTP replace: malformed capture reference"};
        }
        auto const s = ov[tk.number * 2uz];
        auto const e = ov[tk.number * 2uz + 1uz];
        if (s == PCRE2_UNSET || e == PCRE2_UNSET) {
          // 未設定グループのエラーは PCRE2 本体の文脈込みで返す。
          return replace<Pattern, UseJIT>(target, Replacement.view(), option);
        }
        if (s > e || e > target.size()) {
          return std::unexpected{"NTTP replace: malformed live capture offsets"};
        }
        out.append(target.substr(s, e - s));
      }
      append_pos = end;
      if (!is_global) {
        break;  // 非グローバル置換: 最初の 1 件のみ
      }
      auto       next_pos     = PCRE2_SIZE{};
      auto       next_options = uint32_t{};
      auto const next_state   = detail::next_match(md, next_pos, next_options);
      if (not next_state) {
        return std::unexpected{next_state.error()};
      }
      if (not *next_state) {
        break;
      }
      search_pos        = static_cast<size_t>(next_pos);
      iteration_options = next_options;
    }
    out.append(target.substr(append_pos));
    return out;
  }
}

/**
 * @brief NTTP 版高速 replace（互換エイリアス）
 *
 * `replace<Pattern, Replacement>()` に委譲する。戻り値は `replace()` と同じく `std::expected`。
 */
template <fixed_string Pattern, fixed_string Replacement, bool UseJIT = true>
auto replace_unchecked(std::string_view const target, unsigned int const option = PCRE2_SUBSTITUTE_GLOBAL) -> std::expected<std::string, std::string> {
  return replace<Pattern, Replacement, UseJIT>(target, option);
}

/**
 * @brief NTTP 版 match：正規表現をテンプレート引数で指定する完全一致判定
 *
 * `context::match(target, option)` の NTTP 版。
 * partial オプションの扱い (`PCRE2_PARTIAL_SOFT` / `PCRE2_PARTIAL_HARD`) は `context::match` と同じ。
 */
template <fixed_string Pattern, bool UseJIT = true>
auto match(std::string_view const target, unsigned int const option = 0) -> std::expected<bool, std::string> {
  auto ctx_res = detail::try_get_nttp_context<Pattern, UseJIT>();
  if (not ctx_res) {
    return std::unexpected{ctx_res.error()};
  }
  return (*ctx_res)->match(target, option);
}

/**
 * @brief NTTP 版 split：正規表現をテンプレート引数で指定する文字列分割
 *
 * `context::split(target, option)` の NTTP 版。パターンコンパイルは
 * プロセス内で 1 度だけ行われる。
 * コンパイル失敗時は `std::unexpected` を返す（ランタイム例外なし）。
 */
template <fixed_string Pattern, bool UseJIT = true>
auto split(std::string_view const target, unsigned int const option = 0) -> std::expected<std::vector<std::string_view>, std::string> {
  auto ctx_res = detail::get_nttp_context<Pattern, UseJIT>();
  if (not ctx_res) {
    return std::unexpected{ctx_res.error()};
  }
  return (*ctx_res)->split(target, option);
}

#if PCREPP_HAS_GENERATOR
/**
 * @brief NTTP 版 split_view：std::generator を用いた遅列評価版 split
 *
 * `context::split_view(target, option)` の NTTP 版。vector を確保せず、
 * 大量分割時に省メモリ。
 * コンパイル失敗時は `unexpected` を 1 要素だけ返す（ランタイム例外なし）。
 */
template <fixed_string Pattern, bool UseJIT = true>
auto split_view(std::string_view const target, unsigned int const option = 0) -> std::generator<std::expected<std::string_view, std::string>> {
  auto ctx_res = detail::get_nttp_context<Pattern, UseJIT>();
  if (not ctx_res) {
    co_yield std::unexpected{ctx_res.error()};
    co_return;
  }
  for (auto&& part : (*ctx_res)->split_view(target, option)) {
    co_yield std::move(part);
  }
}
#endif

/**
 * @brief NTTP 版正規表現オブジェクト
 *
 * テンプレート引数で指定された正規表現のコンパイル結果を管理します。
 * インスタンス化は軽量で、内部でコンパイル結果がキャッシュされます。
 */
template <fixed_string Pattern, bool UseJIT = true>
struct nttp_regex {
  constexpr nttp_regex() = default;

  /**
   * @brief 最初のマッチを検索
   * @param target 検索対象の文字列
   * @param start 検索開始バイト位置
   * @param option マッチオプション
   * @return std::expected<nttp_match_result<Pattern, UseJIT>, std::string>
   */
  auto find(std::string_view const target, size_t const start = 0uz, unsigned int const option = 0) const { return pcrepp::find<Pattern, UseJIT>(target, start, option); }

  /**
   * @brief 全てのマッチを検索
   * @param target 検索対象の文字列
   * @param option マッチオプション
   * @param start 検索開始バイト位置
   * @return std::expected<match_range<UseJIT, PCRE2_JIT_COMPLETE>, std::string> マッチ結果 range またはエラーメッセージ
   * @note `*result` を反復すると各要素は `match_result`（`get(index|name)` で参照）
   */
  auto find_all(std::string_view const target, unsigned int const option = 0, size_t const start = 0uz) const { return pcrepp::find_all<Pattern, UseJIT>(target, option, start); }

  /**
   * @brief 完全一致を確認 (C7: expected 版)
   * @param target 判定対象の文字列
   * @param option マッチオプション
   * @return std::expected<bool, std::string> 完全一致するか、エラーメッセージ
   */
  auto match(std::string_view const target, unsigned int const option = 0) const -> std::expected<bool, std::string> {
    auto ctx_res = detail::try_get_nttp_context<Pattern, UseJIT>();
    if (not ctx_res) {
      return std::unexpected{ctx_res.error()};
    }
    return (*ctx_res)->match(target, option);
  }

  /**
   * @brief 文字列置換（F14: context に委譲）
   * @param target 置換対象の文字列
   * @param replacement 置換後の文字列
   * @param option 置換オプション
   * @return std::expected<std::string, std::string> 置換結果またはエラーメッセージ
   * @note 途中のマッチエラー時は部分結果を返さず `std::unexpected` を返す。
   */
  auto replace(std::string_view const target, std::string_view const replacement, unsigned int const option = PCRE2_SUBSTITUTE_GLOBAL) const -> std::expected<std::string, std::string> {
    auto ctx_res = detail::try_get_nttp_context<Pattern, UseJIT>();
    if (not ctx_res) {
      return std::unexpected{ctx_res.error()};
    }
    return (*ctx_res)->replace(target, replacement, option);
  }

  /**
   * @brief コールバック置換（F14: context に委譲）
   * @param target 置換対象の文字列
   * @param callback マッチ結果を受け取り置換後文字列を返す関数
   * @return std::expected<std::string, std::string> 置換結果またはエラーメッセージ
   * @note 途中のマッチエラー時は部分結果を返さず `std::unexpected` を返す。
   */
  template <typename F>
    requires std::invocable<F, match_result const&>
  auto replace(std::string_view const target, F&& callback) const -> std::expected<std::string, std::string> {
    auto ctx_res = detail::try_get_nttp_context<Pattern, UseJIT>();
    if (not ctx_res) {
      return std::unexpected{ctx_res.error()};
    }
    return (*ctx_res)->replace(target, std::forward<F>(callback));
  }

  /**
   * @brief 文字列分割（F14: context に委譲）
   * @param target 分割対象の文字列
   * @param option マッチオプション
   * @return std::expected<std::vector<std::string_view>, std::string> 分割結果またはエラーメッセージ
   */
  auto split(std::string_view const target, unsigned int const option = 0) const -> std::expected<std::vector<std::string_view>, std::string> {
    auto ctx_res = detail::get_nttp_context<Pattern, UseJIT>();
    if (not ctx_res) {
      return std::unexpected{ctx_res.error()};
    }
    return (*ctx_res)->split(target, option);
  }

#if PCREPP_HAS_GENERATOR
  /**
   * @brief 文字列分割の lazy view 版（context::split_view に委譲）
   * @param target 分割対象の文字列
   * @param option マッチオプション
   * @return std::generator<std::expected<std::string_view, std::string>> 分割結果。コンパイル失敗時は unexpected を 1 要素返す
   */
  auto split_view(std::string_view const target, unsigned int const option = 0) const -> std::generator<std::expected<std::string_view, std::string>> {
    auto ctx_res = detail::get_nttp_context<Pattern, UseJIT>();
    if (not ctx_res) {
      co_yield std::unexpected{ctx_res.error()};
      co_return;
    }
    co_yield std::ranges::elements_of((*ctx_res)->split_view(target, option));
  }
#endif
};

/**
 * @brief NTTP 版正規表現のコンパイル
 *
 * @tparam Pattern 正規表現パターン
 * @tparam UseJIT JITコンパイルを使用するか
 * @return nttp_regex<Pattern, UseJIT> 正規表現オブジェクト
 */
template <fixed_string Pattern, bool UseJIT = true>
constexpr auto compile() {
  return nttp_regex<Pattern, UseJIT>{};
}

/**
 * @brief リテラル演算子 _re
 *
 * "pattern"_re と記述することで NTTP 版正規表現オブジェクトを生成します。
 */
template <fixed_string Pattern>
constexpr auto operator""_re() {
  return compile<Pattern>();
}

/**
 * @brief NTTP 版: UTF 自動付与版 compile (E9)
 *
 * パターンに非 ASCII 文字が含まれていれば PCRE2_UTF を自動的に付与してコンパイルする。
 * プロセス内で 1 度だけコンパイルし、その後は同じ context を共有する。
 * 「ASCII 中心だが日本語も混じる」という一般的なケースで、PCRE2_UTF の指定忘れを防ぐ。
 *
 * コンパイル失敗時は `std::unexpected` を返す（ランタイム例外なし）。
 *
 * ```cpp
 * auto ctx_res = pcrepp::compile_utf<R"((?<city>[\w\W]+)の(?<item>[\w\W]+))">();
 * if (ctx_res) {
 *   auto const& ctx = **ctx_res;
 *   pcrepp::match_result mr{ctx};
 *   if (ctx.find("東京のラーメン", mr)) {
 *     auto const city = mr["city"]; // PCRE2_UTF 適用済みなので \w が日本語にマッチ
 *   }
 * }
 * ```
 */
template <fixed_string Pattern, bool UseJIT = true>
inline auto compile_utf() -> std::expected<context<UseJIT> const*, std::string> {
  return detail::get_nttp_context<Pattern, UseJIT>();
}

/**
 * @brief Runtime 版: UTF 自動付与版 context::create (E9)
 *
 * `pattern` に非 ASCII 文字が含まれていれば PCRE2_UTF を自動的に付与する。
 * NTTP 版と Runtime 版で「非 ASCII パターン → 自動的に PCRE2_UTF」という
 * ポリシーを統一するためのヘルパ。
 */
inline auto context_create_utf(std::string_view const src, unsigned int const extra_option = 0) -> std::expected<context<true>, std::string> {
  return context<true>::create(src, detail::auto_utf_options(src) | extra_option);
}

template <bool UseJIT, unsigned JITFlags>
inline auto context_create_utf(std::string_view const src, unsigned int const extra_option = 0) -> std::expected<context<UseJIT, JITFlags>, std::string> {
  return context<UseJIT, JITFlags>::create(src, detail::auto_utf_options(src) | extra_option);
}

// frozenchars ライブラリが利用可能な場合、テンプレート引数に指定可能にする
#ifdef PCREPP_HAS_FROZENCHARS
/**
 * @brief frozenchars::FrozenString 版 find（明示API）
 */
template <frozenchars::FrozenString Pattern, bool UseJIT = true>
auto find_frozen(std::string_view const target, size_t const start = 0uz, unsigned int const option = 0) {
  return find<to_fixed_string(Pattern), UseJIT>(target, start, option);
}

/**
 * @brief frozenchars::FrozenString 版 find_all（明示API）
 */
template <frozenchars::FrozenString Pattern, bool UseJIT = true>
auto find_all_frozen(std::string_view const target, unsigned int const option = 0) {
  return find_all<to_fixed_string(Pattern), UseJIT>(target, option);
}

/**
 * @brief frozenchars::FrozenString 版 compile（明示API）
 */
template <frozenchars::FrozenString Pattern, bool UseJIT = true>
constexpr auto compile_frozen() {
  return compile<to_fixed_string(Pattern), UseJIT>();
}

#if PCREPP_ENABLE_FROZENCHARS_NTTP_OVERLOADS
/**
 * @brief frozenchars::FrozenString 版 find（同名オーバーロード）
 */
template <frozenchars::FrozenString Pattern, bool UseJIT = true>
auto find(std::string_view const target, size_t const start = 0uz, unsigned int const option = 0) {
  return find_frozen<Pattern, UseJIT>(target, start, option);
}

/**
 * @brief frozenchars::FrozenString 版 find_all（同名オーバーロード）
 */
template <frozenchars::FrozenString Pattern, bool UseJIT = true>
auto find_all(std::string_view const target, unsigned int const option = 0) {
  return find_all_frozen<Pattern, UseJIT>(target, option);
}

/**
 * @brief frozenchars::FrozenString 版 compile（同名オーバーロード）
 */
template <frozenchars::FrozenString Pattern, bool UseJIT = true>
constexpr auto compile() {
  return compile_frozen<Pattern, UseJIT>();
}
#endif
#endif  // PCREPP_HAS_FROZENCHARS

template <bool UseJIT, unsigned JITFlags>
inline match_result::match_result(context<UseJIT, JITFlags> const& ctx) : match_result(ctx.code_owner) {}

template <bool UseJIT, unsigned JITFlags>
inline match_result::match_result(context<UseJIT, JITFlags> const& ctx, size_t const oversized_capture_count) {
  if (ctx.code_owner && ctx.code && oversized_capture_count > 0uz) {
    holder = std::make_shared<data_holder>(ctx.code_owner, oversized_capture_count);
  }
}

template <bool UseJIT, unsigned JITFlags>
inline iterator<UseJIT, JITFlags>::iterator(context<UseJIT, JITFlags> const* const c, std::string_view const t, size_t const p, unsigned int const o, bool const end,
                                            std::shared_ptr<detail::match_error_state> err)
    : ctx(c), target(t), pos(p), option(o), is_end(end), error_state(std::move(err)) {
  if (!is_end && ctx) {
    result = match_result(*ctx);
    if (auto const rc = ctx->find(target, result, pos, option); not rc || *rc <= 0) {
      if (not rc && error_state) {
        error_state->set(rc.error());
      }
      is_end = true;
    } else {
      auto next_pos    = PCRE2_SIZE{};
      auto next_option = uint32_t{};
      if (auto const next_state = detail::next_match(result.get_data(), next_pos, next_option); not next_state) {
        if (error_state) {
          error_state->set(next_state.error());
        }
        result.clear_match();
        has_next     = false;
        next_options = 0u;
        is_end       = true;
      } else {
        has_next     = *next_state;
        next_offset  = static_cast<size_t>(next_pos);
        next_options = has_next ? next_option : 0u;
        match_number = 1uz;
      }
    }
  }
}

template <bool UseJIT, unsigned JITFlags>
inline auto iterator<UseJIT, JITFlags>::operator++() -> iterator& {
  if (ctx && not is_end) {
    if (not has_next) {
      is_end = true;
      return *this;
    }
    pos                      = next_offset;
    auto const match_options = option | next_options;
    if (auto const rc = ctx->find(target, result, pos, match_options); not rc || *rc <= 0) {
      if (not rc && error_state) {
        error_state->set(rc.error());
      }
      is_end = true;
    } else {
      auto transition_offset  = PCRE2_SIZE{};
      auto transition_options = uint32_t{};
      if (auto const next_state = detail::next_match(result.get_data(), transition_offset, transition_options); not next_state) {
        if (error_state) {
          error_state->set(next_state.error());
        }
        result.clear_match();
        has_next     = false;
        next_options = 0u;
        is_end       = true;
      } else {
        has_next     = *next_state;
        next_offset  = static_cast<size_t>(transition_offset);
        next_options = has_next ? transition_options : 0u;
        ++match_number;
      }
    }
  }
  return *this;
}

}  // namespace pcrepp

namespace std {
template <pcrepp::fixed_string Pattern, bool UseJIT>
struct tuple_size<pcrepp::nttp_match_result<Pattern, UseJIT>> : integral_constant<size_t, pcrepp::nttp_group_count_v<Pattern> + 1uz> {};

template <size_t Index, pcrepp::fixed_string Pattern, bool UseJIT>
struct tuple_element<Index, pcrepp::nttp_match_result<Pattern, UseJIT>> {
  static_assert(Index < pcrepp::nttp_group_count_v<Pattern> + 1uz);
  using type = conditional_t<Index == 0uz, bool, std::string_view>;
};
}  // namespace std

#if __has_include(<format>)
#include <format>
#if defined(__cpp_lib_format) && __cpp_lib_format >= 201907L

/**
 * @brief match_result の std::format 対応
 */
template <>
struct std::formatter<pcrepp::match_result> : std::formatter<std::string_view> {
  template <typename FormatContext>
  auto format(pcrepp::match_result const& res, FormatContext& ctx) const {
    if (not res) {
      return std::formatter<std::string_view>::format(std::string_view{"No Match"}, ctx);
    }
    auto formatted = std::string{};
    formatted += '[';
    for (auto i = 0uz; i < res.size(); ++i) {
      if (i > 0uz) {
        formatted += ", ";
      }
      formatted += res.get(i);
    }
    formatted += ']';
    // 基底 formatter へ委譲して書式指定子 (幅・寄せ・精度) と出力イテレータを正しく反映する
    return std::formatter<std::string_view>::format(std::string_view{formatted}, ctx);
  }
};

/**
 * @brief nttp_match_result の std::format 対応（F8）
 *
 * 出力形式: "[matched, group0, group1, ...]" または "No Match"
 */
template <pcrepp::fixed_string Pattern, bool UseJIT>
struct std::formatter<pcrepp::nttp_match_result<Pattern, UseJIT>> : std::formatter<std::string_view> {
  template <typename FormatContext>
  auto format(pcrepp::nttp_match_result<Pattern, UseJIT> const& res, FormatContext& ctx) const {
    if (not res) {
      return std::formatter<std::string_view>::format(std::string_view{"No Match"}, ctx);
    }
    auto formatted = std::string{"[matched"};
    for (auto const& g : res.groups) {
      formatted += ", ";
      formatted += g;
    }
    formatted += ']';
    // 基底 formatter へ委譲して書式指定子 (幅・寄せ・精度) と出力イテレータを正しく反映する
    return std::formatter<std::string_view>::format(std::string_view{formatted}, ctx);
  }
};

#endif
#endif

#undef PCREPP_NOINLINE
