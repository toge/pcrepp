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

## 新規機能
- `find_all(target, option, start)` — start 引数
- `split(target, option)` — option 引数、`split_view()` — lazy 版
- `try_get<std::string/std::string_view>()` — 文字列版
- `context::match(target, option)` — match_result 不要版
- `match_result::to_tuple<N>()`
- `std::formatter<nttp_match_result>`
- `nttp_regex::replace / split`
- 置換オプション: PCRE2 定数を直接使用（`PCRE2_SUBSTITUTE_GLOBAL` 等）
- `context::capture_count/named_captures/pattern_size/jit_size/options`
- `context::set_*_limit / set_offset_limit`
- `context<UseJIT, JITFlags>`
