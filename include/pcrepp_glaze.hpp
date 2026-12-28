#pragma once

#include "pcrepp.hpp"
#include <glaze/glaze.hpp>

#include <expected>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace pcrepp {

namespace detail {

/// @brief コンパイル済み正規表現の名前付きキャプチャをヒープ確保なしで走査する
///
/// name_table のエントリは pcre2_code 内に NUL 終端文字列として格納されているため、
/// std::string_view で直接参照できる。fn(name) が false を返すと走査を打ち切る。
template <typename Fn>
auto for_each_regex_named_capture(pcre2_code const* const code, Fn&& fn) -> void {
  if (not code) {
    return;
  }
  auto       name_count      = uint32_t{};
  auto       name_entry_size = uint32_t{};
  PCRE2_SPTR name_table      = nullptr;

  if (pcre2_pattern_info(code, PCRE2_INFO_NAMECOUNT, &name_count) != 0 || name_count == 0u) {
    return;
  }
  if (pcre2_pattern_info(code, PCRE2_INFO_NAMEENTRYSIZE, &name_entry_size) != 0 || pcre2_pattern_info(code, PCRE2_INFO_NAMETABLE, &name_table) != 0) {
    return;
  }
  if (not name_table || name_entry_size <= 2u) {
    return;
  }

  auto const max_name_len = static_cast<size_t>(name_entry_size - 2u);
  for (auto i = 0u; i < name_count; ++i) {
    auto const* const entry    = name_table + static_cast<size_t>(i) * static_cast<size_t>(name_entry_size);
    auto const* const name_ptr = reinterpret_cast<char const*>(entry + 2);
    auto const* const nul_pos  = std::char_traits<char>::find(name_ptr, max_name_len, '\0');
    auto const        name_len = nul_pos ? static_cast<size_t>(nul_pos - name_ptr) : max_name_len;
    if (not fn(std::string_view{name_ptr, name_len})) {
      return;
    }
  }
}

template <typename>
inline constexpr bool always_false = false;

/// @brief キャプチャ文字列を指定された型へ変換する（失敗時はエラーメッセージを返す）
template <typename FieldType>
auto parse_field_value(std::string_view const sv) -> std::expected<FieldType, std::string> {
  if constexpr (std::same_as<FieldType, std::string_view>) {
    return sv;
  } else if constexpr (std::same_as<FieldType, std::string>) {
    return std::string{sv};
  } else if constexpr (std::same_as<FieldType, bool>) {
    if (sv == "true" || sv == "1") {
      return true;
    }
    if (sv == "false" || sv == "0") {
      return false;
    }
    return std::unexpected{std::string{"invalid bool value: '"} + std::string{sv} + "'"};
  } else if constexpr (supported_integer_get_type<FieldType>) {
    if (auto const value = try_parse_integer<FieldType>(sv); value.has_value()) {
      return *value;
    }
    return std::unexpected{std::string{"invalid integer value: '"} + std::string{sv} + "'"};
  } else if constexpr (std::same_as<FieldType, float> || std::same_as<FieldType, double>) {
    if (auto const value = try_parse_floating<FieldType>(sv); value.has_value()) {
      return *value;
    }
    return std::unexpected{std::string{"invalid floating-point value: '"} + std::string{sv} + "'"};
  } else {
    static_assert(always_false<FieldType>,
                  "unsupported field type for pcrepp::extract_as. "
                  "supported: string_view, string, bool, integer types, float, double");
  }
}

}  // namespace detail

/**
 * @brief match_result から glaze meta を持つ集成体 T にフィールドをマッピングする
 *
 * 名前付きキャプチャの名前と glaze のフィールド名を照合し、一致するものを代入する。
 * glz::opts でエラーハンドリングを制御:
 * - error_on_unknown_keys: regex の named capture が struct にない場合エラー
 * - error_on_missing_keys: struct field に対応する named capture がない、または
 *   任意グループが未マッチ (`PCRE2_UNSET`) の場合エラー
 *
 * 全体未マッチの `match_result` は常に `unexpected{"no match"}` を返す。
 * 未マッチの任意グループは `error_on_missing_keys` が無効ならフィールドのデフォルト値を保持する。
 * 整数・浮動小数点・bool の変換失敗は `unexpected` を返す。
 *
 * @tparam T glaze::meta または glz::object で登録された集成体型
 * @tparam Opts glaze のオプション (デフォルト: glz::opts{})
 */
template <glz::glaze_object_t T, glz::opts Opts = glz::opts{}>
auto extract_as(match_result const& mr) -> std::expected<T, std::string> {
  if (not mr) {
    return std::unexpected{std::string{"no match"}};
  }

  using reflect_t = glz::reflect<T>;
  constexpr auto N = reflect_t::size;

  /// error_on_unknown_keys: regex 側の named capture が struct に存在するか確認
  if constexpr (Opts.error_on_unknown_keys) {
    auto unknown_name = std::optional<std::string_view>{};
    detail::for_each_regex_named_capture(mr.get_code(), [&](std::string_view const rname) {
      auto found = false;
      [&]<size_t... I>(std::index_sequence<I...>) {
        ((found = found || reflect_t::keys[I] == rname), ...);
      }(std::make_index_sequence<N>{});
      if (not found) {
        unknown_name = rname;
        return false;
      }
      return true;
    });
    if (unknown_name) {
      return std::unexpected{std::string{"unknown named capture: "} + std::string{*unknown_name}};
    }
  }

  T result{};
  std::optional<std::string> error{};

  /// 各フィールドを名前付きキャプチャから代入
  auto assign = [&]<size_t I>() {
    if (error) {
      return;
    }
    auto const& field_name = reflect_t::keys[I];
    auto const  cap_index  = detail::lookup_named_capture(mr.holder->code, field_name);

    if (cap_index < 0) {
      if constexpr (Opts.error_on_missing_keys) {
        error = std::string{"missing named capture: "} + std::string{field_name};
      }
      return;
    }

    auto const capture = mr.try_get<std::string_view>(static_cast<size_t>(cap_index));
    if (not capture) {
      // 任意グループが未マッチ: error_on_missing_keys 時はエラー、それ以外はデフォルト値を保持
      if constexpr (Opts.error_on_missing_keys) {
        error = std::string{"unmatched named capture: "} + std::string{field_name};
      }
      return;
    }

    using raw_field_t = std::decay_t<typename reflect_t::template type<I>>;
    auto parsed       = detail::parse_field_value<raw_field_t>(*capture);
    if (not parsed) {
      error = std::move(parsed.error()) + " (field '" + std::string{field_name} + "')";
      return;
    }
    auto& field_ref = glz::get_member(result, glz::get<I>(reflect_t::values));
    field_ref       = std::move(*parsed);
  };

  [&]<size_t... I>(std::index_sequence<I...>) {
    (assign.template operator()<I>(), ...);
  }(std::make_index_sequence<N>{});

  if (error) {
    return std::unexpected{std::move(*error)};
  }
  return result;
}

/**
 * @brief context で find した結果を glaze 集成体 T にマッピングする
 *
 * @tparam T glaze::meta で登録された集成体型
 * @tparam Opts glaze のオプション
 * @tparam UseJIT JIT コンパイルを使用するか
 */
template <glz::glaze_object_t T, glz::opts Opts = glz::opts{}, bool UseJIT = true, unsigned JITFlags = PCRE2_JIT_COMPLETE>
auto find_as(context<UseJIT, JITFlags> const& ctx, std::string_view target,
             size_t start = 0uz, unsigned int option = 0) -> std::expected<T, std::string> {
  auto mr = ctx.find(target, start, option);
  if (not mr) {
    return std::unexpected{std::move(mr.error())};
  }
  return extract_as<T, Opts>(*mr);
}

/**
 * @brief NTTP 版 find + glaze 集成体マッピング
 *
 * テンプレート引数 Pattern で正規表現を指定し、マッチ結果を glaze meta を持つ
 * 集成体 T に名前付きキャプチャ経由で代入する。
 *
 * @tparam Pattern NTTP 正規表現パターン
 * @tparam T glaze::meta で登録された集成体型
 * @tparam Opts glaze のオプション
 * @tparam UseJIT JIT コンパイルを使用するか
 */
template <fixed_string Pattern, glz::glaze_object_t T,
          glz::opts Opts = glz::opts{}, bool UseJIT = true, unsigned JITFlags = PCRE2_JIT_COMPLETE>
auto find_as(std::string_view target, size_t start = 0uz, unsigned int option = 0)
  -> std::expected<T, std::string> {
  auto const ctx_res = detail::try_get_nttp_context<Pattern, UseJIT, JITFlags>();
  if (not ctx_res) {
    return std::unexpected{ctx_res.error()};
  }
  return find_as<T, Opts, UseJIT, JITFlags>(**ctx_res, target, start, option);
}

/**
 * @brief NTTP 版 find_all + glaze 集成体マッピング
 *
 * 全マッチを検索し、各結果を glaze 集成体 T にマッピングして vector で返す。
 *
 * @tparam Pattern NTTP 正規表現パターン
 * @tparam T glaze::meta で登録された集成体型
 * @tparam Opts glaze のオプション
 * @tparam UseJIT JIT コンパイルを使用するか
 */
template <fixed_string Pattern, glz::glaze_object_t T,
          glz::opts Opts = glz::opts{}, bool UseJIT = true, unsigned JITFlags = PCRE2_JIT_COMPLETE>
auto find_all_as(std::string_view target, unsigned int option = 0)
  -> std::expected<std::vector<T>, std::string> {
  auto const ctx_res = detail::try_get_nttp_context<Pattern, UseJIT, JITFlags>();
  if (not ctx_res) {
    return std::unexpected{ctx_res.error()};
  }
  auto const* ctx_ptr = *ctx_res;

  std::vector<T> results;
  auto range = ctx_ptr->find_all(target, option);
  for (auto const& mr : range) {
    auto r = extract_as<T, Opts>(mr);
    if (not r) {
      return std::unexpected{r.error()};
    }
    results.push_back(std::move(*r));
  }
  if (not range) {
    return std::unexpected{std::string{range.error()}};
  }
  return results;
}

}  // namespace pcrepp
