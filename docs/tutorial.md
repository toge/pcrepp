# pcrepp チュートリアル

このチュートリアルでは、`pcrepp` をはじめて使う人向けに、コンパイルからマッチ取得・置換・NTTP API までを順に説明します。

## 準備

必要なもの:

- C++23 対応コンパイラ（GCC 14+ / Clang 18+ / MSVC 19.36+ 推奨）
- PCRE2 10.49 以降（8-bit 版）
- [fast_float](https://github.com/fastfloat/fast_float)

CMake から利用する場合は `pcrepp::pcrepp` をリンクします。

```cmake
find_package(pcrepp CONFIG REQUIRED)
target_link_libraries(your_target PRIVATE pcrepp::pcrepp)
```

vcpkg の場合は依存に `pcrepp` を追加してください。`add_subdirectory` や FetchContent でも利用できます。

## 1. 正規表現をコンパイルして検索する

`pcrepp::context<>::create()` でパターンをコンパイルします。失敗時は例外ではなく `std::expected` のエラーとして返ります。

```cpp
#include "pcrepp.hpp"
#include <iostream>

int main() {
  auto ctx_res = pcrepp::context<>::create(R"((?<name>\w+):\s*(?<value>\d+))");
  if (not ctx_res) {
    std::cerr << "Compile error: " << ctx_res.error() << '\n';
    return 1;
  }
  auto const& ctx = *ctx_res;

  auto match_res = ctx.find("age: 30");
  if (not match_res) {
    std::cerr << "Match error: " << match_res.error() << '\n';
    return 1;
  }
  if (not *match_res) {
    std::cout << "no match\n";
    return 0;
  }

  auto const& mr = *match_res;
  std::cout << "whole: " << mr[0] << '\n';        // "age: 30"
  std::cout << "name:  " << mr["name"] << '\n';   // "age"
  std::cout << "value: " << mr.get<int>("value") << '\n'; // 30
}
```

`match_result` は名前付きキャプチャを `[]` や `get()` で取得できます。`get<int>` / `get<double>` のように型を指定すると、文字列を数値へ変換して返します（変換に失敗した場合は型のデフォルト値）。変換失敗を区別したい場合は `try_get<int>()` を使います。

## 2. すべてのマッチを列挙する

`find_all()` はマッチを遅延列挙する range を返します。

```cpp
auto ctx_res = pcrepp::context<>::create(R"((?<key>\w+):\s*(?<value>\d+))");
auto const& ctx = *ctx_res;

auto range = ctx.find_all("apple: 100, banana: 200");
for (auto const& mr : range) {
  if (mr) {
    std::cout << mr["key"] << " = " << mr.get<int>("value") << '\n';
  }
}
if (not range) {
  std::cerr << "iteration error: " << range.error() << '\n';
}
```

反復中に発生したマッチエラーは `range.error()` で確認できます。開始位置を指定したい場合は `find_all(target, option, start)` の第 3 引数を使います。

## 3. 置換する

文字列による置換と、ラムダ式による動的置換の両方をサポートします。動的置換で `std::format` を使う場合は `<format>` をインクルードしてください。

```cpp
auto ctx_res = pcrepp::context<>::create(R"((?<key>\w+):(?<value>\d+))");
auto const& ctx = *ctx_res;

auto replaced = ctx.replace("age:30 height:180", "$2=$1"); // PCRE2_SUBSTITUTE_GLOBAL が既定
if (replaced) {
  std::cout << *replaced << '\n'; // "30=age 180=height"
}

auto dynamic_res = ctx.replace("price:250", [](auto const& mr) {
  auto const value = mr.template get<int>("value");
  return std::format("{} USD", value / 100);
});
if (dynamic_res) {
  std::cout << *dynamic_res << '\n';
}
```

置換オプションには `PCRE2_SUBSTITUTE_EXTENDED` などの PCRE2 定数を直接指定できます。

## 4. 分割する

`split()` は `std::expected<std::vector<std::string_view>, std::string>` を返します。C++23 の `<generator>` が使える環境では `split_view()` で遅延分割できます。

```cpp
auto ctx_res = pcrepp::context<>::create(R"(\s*,\s*)");
auto const& ctx = *ctx_res;

if (auto parts = ctx.split("a, b, c"); parts) {
  for (auto const& part : *parts) {
    std::cout << '[' << part << ']';
  }
}
```

## 5. NTTP API でコンパイル時パターンを指定する

パターンをテンプレート引数として渡すと、パターンのキャッシュや構造化束縛・名前付き取得を簡潔に書けます。

```cpp
auto res = pcrepp::find<R"((?<key>\w+):(?<value>\d+))">("age:30");
if (res && *res) {
  auto const [matched, whole, key, value] = *res;
  if (matched) {
    std::cout << key << " = " << value << '\n'; // value は std::string_view
  }
}

auto all = pcrepp::find_all<R"((\w+):(\d+))">("age:30 height:180");
if (all) {
  for (auto const& mr : *all) {
    std::cout << mr.get(1) << '=' << mr.get(2) << '\n';
  }
}
```

`pcrepp::compile<Pattern>()` やリテラル演算子 `_re` で `nttp_regex` オブジェクトを作ることもできます。

```cpp
auto const re = pcrepp::compile<R"((\d+))">();
auto replaced = re.replace("a1b22", "[$1]");
```

`find` / `find_all` は `std::expected` を返すため、コンパイルエラーやマッチエラーを明示的に処理できます。

## 6. エラーと制限を扱う

`pcrepp` は例外を投げません。関数は `std::expected` を返し、`-fno-exceptions` でもビルドできます。

```cpp
auto bad = pcrepp::context<>::create(R"((unclosed)");
if (not bad) {
  std::cerr << bad.error() << '\n'; // オフセットと PCRE2 のエラーメッセージ
}

auto ctx_res = pcrepp::context<>::create(R"((*NO_START_OPT)(a+)+b)");
if (ctx_res) {
  auto& ctx = *ctx_res;
  ctx.set_match_limit(10'000); // 必要に応じて PCRE2 の制限を設定
  auto r = ctx.find("aaaaaaaaaaaaaaaaaaaaaaaa!");
  if (not r) {
    std::cerr << r.error() << '\n'; // Match error at code -47: match limit exceeded
  }
}
```

日本語などの非 ASCII 文字を含むパターンでは、`compile_utf<Pattern>()` / `context_create_utf()` が `PCRE2_UTF` を自動付与します。

## 次のステップ

- 詳しい API: [README の API リファレンス](../README.md#api-リファレンス)
- 性能比較: [benchmark.md](../benchmark.md)
- 開発・貢献: [CONTRIBUTING.md](../CONTRIBUTING.md)
