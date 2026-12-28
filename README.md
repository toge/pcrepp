# pcrepp

[![CI](https://github.com/toge/pcrepp/actions/workflows/ci.yml/badge.svg)](https://github.com/toge/pcrepp/actions/workflows/ci.yml)
[![License: MIT](https://img.shields.io/badge/License-MIT-yellow.svg)](LICENSE)
![C++23](https://img.shields.io/badge/C%2B%2B-23-blue.svg)

PCRE2 (Perl Compatible Regular Expressions, 8-bit) の正規表現機能を、C++23 の `std::expected` ベース API で型安全に扱うヘッダーオンリーラッパーです。例外なしビルド (`-fno-exceptions`) に対応し、NTTP によるコンパイル時パターン指定とプロセス内キャッシュを備えます。

```cpp
#include "pcrepp.hpp"
#include <iostream>

int main() {
  auto const res = pcrepp::find<R"((?<key>\w+):(?<value>\d+))">("age:30");
  if (res && *res) {
    std::cout << (*res).get<"key">() << " = " << (*res).get<"value">() << "\n";
  }
}
```

- チュートリアル: [docs/tutorial.md](docs/tutorial.md)
- API リファレンス: [API リファレンス](#api-リファレンス)
- オンライン実行: [Compiler Explorer の PCRE2 実行例](https://godbolt.org/z/3qoY8eT3M)（pcrepp は PCRE2 10.49+ 必須のため、CE の PCRE2 が更新され次第 pcrepp 本体のデモを追加予定。リンク先に同等の pcrepp コードを併記）
- 貢献ガイド: [CONTRIBUTING.md](CONTRIBUTING.md)

## 特徴

- **モダンな C++ 設計**: C++23 以上の機能を活用（`std::expected`, `std::ranges`, `std::format`, `std::generator` など）。
- **ヘッダーオンリー**: `pcrepp.hpp` をインクルードするだけで利用可能。
- **直感的な API**: 名前付きキャプチャグループへのアクセス、イテレータによる全マッチの列挙、ラムダ式を用いた動的置換などをサポート。
- **高性能**: 必要に応じて PCRE2 の JIT コンパイルをサポート。

## 動作要件

- **C++ コンパイラ**: C++23 以降をサポートするコンパイラ（GCC 14+, Clang 18+, MSVC 19.36+ 推奨）。
- **依存ライブラリ**: PCRE2 10.49 以降 (8-bit 版)、[fast_float](https://github.com/fastfloat/fast_float) (数値変換に必須)。

## インストール方法

### vcpkg を使用する場合

`vcpkg.json` に以下の依存関係を追加してください。

```json
{
  "dependencies": [
    "pcrepp"
  ]
}
```

### CMake プロジェクトへの組み込み

`fetch_content` や `add_subdirectory` でプロジェクトに追加し、`pcrepp::pcrepp` ターゲットをリンクしてください。

```cmake
find_package(pcrepp CONFIG REQUIRED)
target_link_libraries(your_target PRIVATE pcrepp::pcrepp)
```

`add_subdirectory` / FetchContent 利用時は `PCREPP_BUILD_TESTS=OFF`・`PCREPP_BUILD_BENCHMARKS=OFF` が既定です（トップレベル時のみテスト既定 ON）。必要に応じて明示的に切り替えてください。

### ソースからビルド・テストする場合

依存は vcpkg で取得します。トップレベルビルドではテストが既定で有効なため、テスト用の manifest feature `tests` を有効にして構成します。

```sh
export VCPKG_ROOT=/path/to/vcpkg
cmake -B build -DCMAKE_TOOLCHAIN_FILE="$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake" \
  -DVCPKG_MANIFEST_FEATURES=tests
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

ベンチマークもビルドする場合は、`benchmarks` feature に加えて `-DPCREPP_BUILD_BENCHMARKS=ON` を指定します（Glaze 連携を試す場合は `glaze` feature も追加し、`-DWITH_GLAZE=ON` を指定してください）。

```sh
cmake -B build-bench -DCMAKE_TOOLCHAIN_FILE="$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake" \
  -DVCPKG_MANIFEST_FEATURES="tests;benchmarks" \
  -DCMAKE_BUILD_TYPE=Release -DPCREPP_BUILD_BENCHMARKS=ON
cmake --build build-bench --parallel
```

テスト・ベンチマークをビルドせずライブラリだけを構成する場合は、トップレベルではテストが既定で有効なため `PCREPP_BUILD_TESTS=OFF` を明示します（`PCREPP_BUILD_BENCHMARKS` は既定 OFF ですが、別用途の build ディレクトリを再利用する場合は明示指定が安全です）。

```sh
cmake -B build-lib -DCMAKE_TOOLCHAIN_FILE="$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake" \
  -DPCREPP_BUILD_TESTS=OFF -DPCREPP_BUILD_BENCHMARKS=OFF
```

開発環境や検証コマンドの詳細は [CONTRIBUTING.md](CONTRIBUTING.md) を参照してください。

## API リファレンス

### `pcrepp::context<UseJIT, JITFlags>`
正規表現のコンパイルと検索・置換操作を管理するメインクラスです。

- **`static create(src, option)`**: `std::expected` を返すファクトリメソッド。
- **`compile(src, option)`**: パターンをコンパイルします。
- **`find(target, match_result, start, option)`**: 単一のマッチを検索し、既存の `match_result` に書き込みます。
- **`find(target, start, option)`**: 単一のマッチを検索し、`match_result` を戻り値で返します。
- **`match(target, match_result, option)`** / **`match(target, option)`**: 完全一致を判定します。
- **`replace(target, replacement, option)`**: 文字列による全置換を行います。
- **`replace(target, callback)`**: ラムダ式を用いた動的置換を行います。
- **`find_all(target, option, start)`**: すべてのマッチを巡回するための Range を返します。
- **`split(target, option)`**: `std::expected<std::vector<std::string_view>, std::string>` を返す分割 API です。
- **`split_view(target, option)`**: `std::generator<std::expected<std::string_view, std::string>>` を返す lazy 分割 API です（C++23）。
- **`capture_count()` / `named_captures()` / `pattern_size()` / `jit_size()` / `options()`**: パターン情報を取得します。
- **`set_match_limit()` / `set_depth_limit()` / `set_heap_limit()` / `set_offset_limit()`**: PCRE2 の match context 制限を設定します。
- **`clear_limits()`**: 実行時に設定した制限をすべて解除し、可能なら JIT 実行へ復帰します（パターン内蔵の `(*LIMIT_...)` は解除できません）。

### `pcrepp::find<"..."> / pcrepp::find_all<"...">` (NTTP API)


正規表現をテンプレート引数（NTTP: Non-Type Template Parameter）で直接指定するヘルパー関数です。`find` / `find_all` は `std::expected` を返します。

#### `find<Pattern>(target, start = 0, option = 0)`

```cpp
auto result = pcrepp::find<R"((?<key>\w+):(?<value>\d+))">("age:30");
if (result && *result) {
  auto whole = pcrepp::get<1>(*result);
  auto key = result->get<"key">();
  auto value = result->get<"value">();
}

// 構造化束縛にも対応
if (auto r = pcrepp::find<R"((\w+):(\d+))">("age:30"); r && *r) {
  auto [matched, whole, key, value] = *r;
  (void)matched;
  (void)whole;
  (void)key;
  (void)value;
}
```

- **戻り値**: `std::expected<nttp_match_result<Pattern, ...>, std::string>`
- **要素順序**: `find<Pattern>` は `[matched, whole, g1, ...]`（N+2 要素）
- **名前付き取得**: `result.get<"name">()`
- **エラー時**: `expected::error()` で取得（`find_unchecked` も `expected` を返す）

#### `find_all<Pattern>(target, option = 0, start = 0)`

すべてのマッチを取得します。戻り値は `std::expected<match_range, std::string>` で、`*all` は `match_result` を遅延列挙する range です（各 `match_result` は `get(index|name)` で参照）。

```cpp
auto all = pcrepp::find_all<R"((?<key>\w+):(?<value>\d+))">("age:30 height:180");
if (!all) {
  // コンパイル/初期化エラー: all.error()
  return;
}
for (auto const& mr : *all) {
  std::cout << "Key: " << mr.get("key") << ", Value: " << mr.get("value") << "\n";
}
```

- **戻り値**: `std::expected<match_range, std::string>`（`match_range` は `match_result` の view）
- **エラー時**: コンパイル/初期化エラーは `expected` で返る。反復中のマッチエラーは range が false になり `range.error()` で取得できる（`context::find_all` と同じ契約）

#### `compile<Pattern>() / "..."_re`

`nttp_regex<Pattern>` オブジェクトを生成し、以下を利用できます。

- **`re.find(target, start, option)`**
- **`re.find_all(target, option, start)`**
- **`re.match(target, option)`** (`std::expected<bool, std::string>`)
- **`re.replace(target, replacement, option)`** / **`re.replace(target, callback)`**
- **`re.split(target, option)`** (`std::expected<std::vector<std::string_view>, std::string>`)
- 置換オプションには PCRE2 定数を直接使用（`PCRE2_SUBSTITUTE_GLOBAL`, `PCRE2_SUBSTITUTE_EXTENDED` など）

#### 利点

- **構造化束縛しやすい**: `find` は tuple-like なので `auto [matched, whole, ...] = *r;` のように展開できる
- **型安全**: NTTP `find` のタプル型はコンパイル時に確定するため、IDE 補完やコンパイラチェックが効きやすい
- **簡潔**: パターンをコンパイル時に固定でき、NTTP API を `expected` ベースで統一的に扱える

### `pcrepp::match_result`
個別のマッチング結果を保持するクラスです。

- **`get<T = std::string_view>(index / name)`**: 指定したインデックスまたは名前のグループを取得します。`T` には `std::string_view`、`std::string`、`float`、`double`、各種整数型を指定でき、未対応型はコンパイルエラーになります。数値変換に失敗した場合はその型のデフォルト値を返します。`name` は NUL 終端されている必要はなく、内部で NUL 終端バッファにコピーされます。
- **`try_get<T>(index / name)`**: `std::string_view` / `std::string` / 数値型に対応。変換失敗・範囲外・名前未マッチは `std::nullopt`。
- **`to_tuple<N>()`**: キャプチャを tuple 化します。
- **`operator[]`**: `get` のエイリアス。
- **`size()`**: キャプチャグループの数を返します。
- **`start_pos() / end_pos()`**: マッチした箇所の開始/終了位置を返します。
- **`begin() / end()`**: キャプチャグループを巡回するためのイテレータを返します。
- **`operator bool()`**: マッチに成功したかどうかを判定します。

## 使い方

```cpp
#include <iostream>
#include <format>
#include <string_view>
#include "pcrepp.hpp"

auto main() -> int {
  using namespace std::string_view_literals;

  // 1. 正規表現のコンパイル
  auto ctx_res = pcrepp::context<>::create(R"((?<name>\w+):\s*(?<value>\d+))");
  if (not ctx_res) {
    std::cerr << "Compile error: " << ctx_res.error() << "\n";
    return 1;
  }
  auto const& ctx = *ctx_res;

  auto const target = "Apple: 100, Banana: 200"sv;

  // 2. 検索とマッチ結果の取得
  std::cout << "--- match_result features ---\n";
  for (auto const& res : ctx.find_all(target)) {
    if (not res) continue;

    std::cout << "Match: " << res[0] << "\n"; // インデックスアクセス
    std::cout << "  Name:  " << res["name"] << "\n"; // 名前によるアクセス
    std::cout << "  Value: " << res.get<int>("value") << "\n"; // 型変換付きアクセス

    std::cout << "  All groups: ";
    for (auto const& group : res) {
      std::cout << "\"" << group << "\" ";
    }
    std::cout << "\n";
    std::cout << std::format("  Formatted: {}\n", res); // std::format 対応
  }

  auto first_res = ctx.find(target);
  if (first_res && *first_res) {
    std::cout << "\nFirst match via return value: " << (*first_res)["name"] << "\n";
  }

  // 3. ラムダ式を用いた動的置換
  std::cout << "\n--- Dynamic Replacement (Lambda) ---\n";
  auto dynamic_res = ctx.replace(target, [](auto const& res) {
    auto const value = res.template get<int>("value");
    return std::format("{}({} USD)", res["name"], value / 100);
  });
  if (not dynamic_res) {
    std::cerr << dynamic_res.error() << "\n";
    return 1;
  }
  std::cout << "Original: " << target << "\n";
  std::cout << "Replaced: " << *dynamic_res << "\n";

  return 0;
}
```

### NTTP API を使った簡潔な例

```cpp
#include <iostream>
#include <tuple>
#include <string_view>
#include "pcrepp.hpp"

auto main() -> int {
  using namespace std::string_view_literals;

  auto const target = "age:30 height:180"sv;

  // NTTP 版の find_all で全マッチを取得
  auto const all = pcrepp::find_all<R"((\w+):(\d+))">(target);

  std::cout << "--- NTTP find_all ---\n";
  if (all) {
    for (auto const& mr : *all) {
      std::cout << "Key: " << mr.get(1) << ", Value: " << mr.get(2) << "\n";
    }
  }

  // NTTP 版の find で最初のマッチを取得
  if (auto const first = pcrepp::find<R"((\w+):(\d+))">(target); first && *first) {
    auto const& [matched, whole, key, value] = *first;
    if (matched) {
      std::cout << "\nFirst match: " << key << " = " << value << "\n";
    }
  }

  return 0;
}
```

## ベンチマーク

pcrepp と raw PCRE2 のパフォーマンス比較は [benchmark.md](benchmark.md) を参照してください。

## ライセンス

このプロジェクトは [MIT ライセンス](LICENSE) の下で公開されています。
