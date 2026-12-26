# pcrepp v0.1 → v0.2 マイグレーションガイド

## 破壊的変更

### 1. C++ 標準フロアが C++23 に引き上げ
- 必要: GCC 14+ / Clang 18+ / MSVC 19.36+

### 2. `pcrepp::find<Pattern>()` が `std::expected` を返すよう変更

**旧 (v0.1):**
```cpp
auto [matched, whole, key] = pcrepp::find<R"((\w+))">("hello");
if (!matched) return;
```

**新 (v0.2):**
```cpp
auto r = pcrepp::find<R"((\w+))">("hello");
if (!r) { /* compile/match error: r.error() */ return; }
auto [matched, whole, key] = *r;
if (!matched) return;
```

> `pcrepp::find_unchecked<...>()` も同じく `std::expected` を返します（`find` への互換エイリアス）。

### 3. `context::replace(target, callback)` が `expected` を返すよう変更

**旧:**
```cpp
std::string result = ctx.replace(target, [](auto& m){ return "..."; });
```

**新:**
```cpp
auto r = ctx.replace(target, [](auto const& m){ return "..."; });
if (!r) { /* error */ return; }
std::string result = *r;
```

> `replace_unchecked(...)`（context メンバ / NTTP フリー関数）も同じく `std::expected` を返します。`unchecked` は旧来の互換名で、例外を投げる版ではありません。

### 4. `nttp_regex::match()` が `expected` を返すよう変更

**旧:**
```cpp
bool matched = re.match(target);
```

**新:**
```cpp
auto r = re.match(target);
if (!r) { /* error */ return; }
bool matched = *r;
```

### 5. `match_result::operator[](int)` の負値は空文字列を返す

負のインデックスは範囲外として扱われ、`get()` と同様に空の `std::string_view` を返します（例外は投げません）。

### 6. `context::match()` が終端位置手動検証に変更（JIT + PCRE2_ENDANCHORED 非互換対処）

内部実装変更。動作は同じ（完全一致判定）。

### 7. `split` / `split_view` が `std::expected` を返すよう変更

- `context::split(target, option)` は `std::expected<std::vector<std::string_view>, std::string>` を返します。
- `context::split_view(target, option)` の各要素は `std::expected<std::string_view, std::string>` です。
- NTTP 版の `pcrepp::split` / `pcrepp::split_view` / `nttp_regex::split` も同様です。

**旧:**
```cpp
for (auto part : ctx.split(target)) { /* ... */ }
```

**新:**
```cpp
auto parts = ctx.split(target);
if (!parts) { /* error: parts.error() */ return; }
for (auto part : *parts) { /* ... */ }
```

### 8. NTTP 版 `find_all` の戻り値型が `std::expected` に変更

`pcrepp::find_all<Pattern>()` / `nttp_regex::find_all()` は `std::expected<match_range<UseJIT, PCRE2_JIT_COMPLETE>, std::string>` を返します。各要素は `match_result` です。

```cpp
auto all = pcrepp::find_all<R"((\w+))">("a b");
if (!all) { /* compile error */ return; }
for (auto const& mr : *all) {
  if (mr.get(1) == "a") { /* ... */ }
}
if (!*all) { /* iteration error: all->error() */ }
```

### 9. PCRE2 の最小バージョンを 10.49 に引き上げ

`include/pcrepp.hpp` は PCRE2 10.49 未満でコンパイルエラーになります。vcpkg の manifest では `pcre2 >= 10.50` を要求します。

### 10. CMake オプション名と既定値の変更

- テスト/ベンチのオプションは `PCREPP_BUILD_TESTS` / `PCREPP_BUILD_BENCHMARKS` に変更されました（`BUILD_TEST` / `BUILD_BENCH` はトップレベルビルド時のみの互換エイリアス）。
- `add_subdirectory` / `FetchContent` で取り込んだ場合のテスト・ベンチ既定値は OFF です。
- vcpkg のテスト/ベンチ/Glaze 用依存は manifest feature (`tests` / `benchmarks` / `glaze`) に分離され、開発時は `-DVCPKG_MANIFEST_FEATURES="tests;benchmarks;glaze"` のように指定します。

### 11. `frozenchars::FrozenString` 同名 NTTP オーバーロードはオプトイン

`pcrepp::find<Pattern>` 等の曖昧性回避のため、`frozenchars::FrozenString` を直接 NTTP に渡す同名オーバーロードは既定で無効です。利用する TU では `pcrepp.hpp` を取り込む前に `PCREPP_ENABLE_FROZENCHARS_NTTP_OVERLOADS` を `1` に定義してください（`find_frozen` / `find_all_frozen` は常に利用可能）。

## 新規機能
- `find_all(target, option, start)` — start 引数
- `split(target, option)` — option 引数、`split_view()` — lazy 版
- `try_get<std::string/std::string_view>()` — 文字列版
- `context::match(target, option)` — match_result 不要版
- `match_result::to_tuple<N>()`
- `std::formatter<nttp_match_result>`
- `nttp_regex::replace / split / split_view`
- NTTP 高速置換: `replace<Pattern, Replacement>()` / `replace_unchecked<Pattern, Replacement>()`
- 置換オプション: PCRE2 定数を直接使用（`PCRE2_SUBSTITUTE_GLOBAL` 等）
- `context::capture_count/named_captures/pattern_size/jit_size/options`
- `context::set_*_limit / set_offset_limit`
- `context<UseJIT, JITFlags>`
- `frozenchars::FrozenString` パターン対応
- UTF-8 自動判定（`compile_utf` / `context_create_utf`）
- Glaze 連携（`WITH_GLAZE` 有効時の `pcrepp_glaze.hpp`）
