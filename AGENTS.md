# AGENTS.md

`pcrepp` は PCRE2 を C++23 で扱うための **ヘッダーオンリー** ラッパライブラリです。実装は `include/pcrepp.hpp` の 1 ファイルにすべて収まっています。

## エントリポイント

- ライブラリ本体: `include/pcrepp.hpp` (単一ヘッダ、Doxygen 日本語コメント)
- 公開 CMake ターゲット: `pcrepp::pcrepp` (INTERFACE ライブラリ)
- 依存: `PCRE2::8BIT`, `FastFloat::fast_float` (必須)、`frozenchars::frozenchars` (任意、NTTP 連携のため)。`ctre` は **ベンチマーク時のみ任意** (`WITH_CTRE=ON` かつ `PCREPP_BUILD_BENCHMARKS=ON`)。
- ランタイム PCRE2 シンボル定義: `PCRE2_CODE_UNIT_WIDTH 8`

## 主要 API

- `pcrepp::context<UseJIT = true>`: コンパイル済み正規表現。`create()` は `std::expected<context, std::string>`、コンストラクタは失敗時に `std::abort()` する（例外なし）。
- `pcrepp::match_result`: キャプチャ取得。`get<T>(index_or_name)` で `std::string_view` / `std::string` / 整数 / `float` / `double` を取得。数値変換失敗は `T{}` を返す。`try_get<T>()` は `std::optional<T>`。
- NTTP 版: `pcrepp::find<"...">`, `pcrepp::find_all<"...">(target, option, start)`, `pcrepp::match<"...">(target)` (完全一致), `pcrepp::replace<"...">(target, replacement[, option])` / `replace<"...">(target, callback)`, `pcrepp::split<"...">`, `pcrepp::split_view<"...">` (要 `<generator>`), `pcrepp::compile<"...">()`, `R"(...)"_re` リテラル。`find` の戻り値は tuple-like で構造化束縛可。`replace` / `replace_unchecked` フリー関数はパターンを `get_nttp_context` キャッシュに委譲する (nttp_regex::replace と同じ経路)。パターン情報クエリ (`capture_count` 等) は `pcrepp::compile_utf<Pattern>()` で取得した context 経由で利用する。
- NTTP 高速 replace: `pcrepp::replace<Pattern, Replacement>(target)` / `pcrepp::replace_unchecked<Pattern, Replacement>(target)` (両方をテンプレート引数に取る 2 引数版)。置換文字列を constexpr トークン化 (`detail::for_each_nttp_repl_token` / `detail::nttp_repl_scan`) して pcre2_substitute を介さず ovector 直接 emit するため約 -40% 高速。対応構文は `$$` / `$n` / `${n}` / `${name}` / `$name` のみ。対応外構文・範囲外参照・未知名前は既存ランタイム経路へ自動フォールバックし PCRE2 と同一のエラー挙動を維持する。未マッチグループ参照は PCRE2 デフォルト同様エラー (`PCRE2_SUBSTITUTE_UNSET_EMPTY` 非対応)。テストは `[nttp_replace][fast]` タグ。
- 内部: `pcrepp::detail::count_capture_groups` (constexpr)、`pcrepp::detail::tls_match_data_cache` (TLS バッファ再利用)。
- CTRE 連携: 公開ライブラリ本体には含めず、`bench/` のベンチマーク比較用途に限定。`WITH_CTRE=ON` 時のみ `bench_main` に `WITH_CTRE=1` を付与して `ctre::ctre` をリンクする。

## ビルド

スクリプトは vcpkg を前提 (toolchain は `~/vm/vcpkg` を見にいく、編集は `build.sh` 内の `VCPKG_ROOT` パス)。

```sh
# Linux (デフォルト: shared、x64-linux-static triplet)
./build.sh
./build.sh static         # build_static/ に static ビルド

# クロスコンパイル
./build_mingw.sh              # MinGW64 (build_mingw64/)
./build_mingw.sh build_win64  # Windows 64bit (build_win64/)
./build_win64.sh              # 上記 build_win64 の互換エイリアス

# CTRE 比較ベンチ付き
cmake -B build_ctre -DCMAKE_TOOLCHAIN_FILE=$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake -DVCPKG_MANIFEST_FEATURES="tests;benchmarks" -DCMAKE_BUILD_TYPE=Release -DPCREPP_BUILD_BENCHMARKS=ON -DWITH_CTRE=ON
cmake --build build_ctre --parallel
```

C++ 標準は `cxx_std_23` 固定。GCC/Clang では `-O3 -march=native`、`-Wall -Wextra -pedantic` 等の最適化・警告フラグは **pcrepp をトップレベルプロジェクトとしてビルドする場合のみ** 付与され (コンシューマへの漏出防止)、`-g3` は GCC 時に付く。

## テスト (Catch2)

ビルド成果物: `build/test/all_test`。CTest 上は `all_test` 1 件の登録。

```sh
# 一括実行
cd build && ctest -V            # = ./test.sh
./build/test/all_test           # Catch2 実行ファイル直接呼び出し

# タグで絞り込み
./build/test/all_test "[nttp_find]"
./build/test/all_test "[match_result]"
./build/test/all_test "[tls]"

# テスト一覧
./build/test/all_test --list-tests
```

主要タグ: `[basic]`, `[match_result]`, `[nttp_find]`, `[nttp]`, `[tls]`, `[zero_width]`, `[capture_count]`, `[find_all]`, `[options]`, `[frozenchars]`, `[nul_safety]`。

## コーディング規約

- `.clang-format`: LLVM ベース、**インデント 2 スペース・最大幅 200・左寄せポインタ (`int* p`)**、連続宣言/代入を揃える、`BreakBeforeBraces: Attach`。
- `.clang-tidy`: `cppcoreguidelines-*` / `bugprone-*` / `modernize-*` / `performance-*` を有効。識別子は **lower_case**（変数・メンバ・関数・定数/constexpr）を基本に強制 (`readability-identifier-naming`)。既存の公開定数（`no_utf_check` / `use_tls` など）と整合させる。
- 言語機能: C++20 concept、`std::expected`、`std::ranges`、`std::format` を常用。
- コメント: **Doxygen 形式で日本語**。内部状態や分岐意図を 1〜数行で記述する流儀。新規 API 追加時はこのスタイルに揃える。
- ヘッダオンリーの都合で `inline` テンプレートメンバ関数のみ `.hpp` 末尾に定義が置かれている (例: `match_result::match_result(context const&)`)。

## 実装上の注意 / 落とし穴

- **`PCREPP_ENABLE_FROZENCHARS_NTTP_OVERLOADS`**: デフォルト 0。文字列リテラル NTTP (`find<"...">`) と `frozenchars::FrozenString` NTTP の曖昧性回避のため。`frozenchars::FrozenString` を直接 NTTP に渡したい TU では `pcrepp.hpp` を取り込む前に `#define PCREPP_ENABLE_FROZENCHARS_NTTP_OVERLOADS 1` する (`test/test_nttp_frozenchars.cpp` 参照)。
- **TLS バッファ**: `pcre2_match_data` を `thread_local` で再利用 (`detail::tls_match_data_cache`)。キャプチャ数が縮んでも `pcre2_match_data_create_from_pattern` で再確保するので安全。マルチスレッドで異なるパターンを使う場合はこのキャッシュが効く。
- **ゼロ長マッチ**: イテレータ (`iterator::operator++`) で `start == end` のとき必ず 1 文字進める。`replace(target, callback)` も同様に 1 進める。重複マッチ回避の核なので変更時は全テスト (`[zero_width]`, `[tls][stress]`) を確認。
- **`count_capture_groups`**: `constexpr` で完全実装。`(?#comment)` / `(*VERB)` / `\Q...\E` / `(?|...)` branch reset / 文字クラス内の括弧をすべて考慮。NTTP 戻り値のタプル長を確定させる唯一の情報源なので、ここを壊すと NTTP 系の全テストが静的アサートで落ちる。
- **NUL 終端**: `pcre2_substring_number_from_name` は NUL 終端を要求するため、名前付きキャプチャは内部で NUL 終端バッファにコピーする (`detail::lookup_named_capture`)。`std::string_view` を直接渡しても安全。
- **`std::format`**: `match_result` 用フォーマッタは `<format>` があるときのみ提供。GCC 14+ / Clang 18+ 想定。
- **CMake ターゲット名**: コンシューマは `pcrepp::pcrepp` を `PRIVATE` / `PUBLIC` リンクし、`#include "pcrepp.hpp"` するだけ。
- **`count_capture_groups` リファクタリングは保留中**: 状態変数を `parse_state` 構造体にまとめて可読性を上げる試みは、constexpr 関数内でローカル定義した `parse_state` のメンバが `std::array<br_state, 64>` へのインデックスアクセス時に「`array subscript value '0' is outside the bounds`」を発して、`test/test_capture_count.cpp` の branch reset 系 `static_assert` 6 件がコンパイルエラーになった (性能劣化ではなく機能破損のため修正を破棄)。可読性改善が必要であれば `parse_state` を `detail::` 名前空間の関数外で定義し、`std::array` のサイズを constexpr 評価可能な定数として外出しにしてから着手すること。

## 検証チェックリスト

変更を加えたら、最低限以下を確認する。

```sh
cmake --build build --parallel
cd build && ctest --output-on-failure
./build/test/all_test --list-tests >/dev/null   # バイナリ健全性
```

コンシューマ (サブプロジェクト / インストール) スモークテスト `consumer_smoke` は configure+build+install を複数回実行するため重く、既定では CTest に登録されない (CI の linux-gcc ジョブのみ実行)。手動で実行する場合:

```sh
cmake -B build -DPCREPP_ENABLE_CONSUMER_SMOKE=ON -DCMAKE_TOOLCHAIN_FILE=$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake -DVCPKG_MANIFEST_FEATURES=tests && cd build && ctest -R consumer_smoke --output-on-failure
```

NTTP 関連を触った場合は `count_capture_groups` 系の `static_assert` を含む `[capture_count]` テストと `[nttp_find]` を必ず通す。TLS/スレッド周りを触った場合は `[tls][stress]` テスト (5000 回イテレーション) を通す。

例外送出 (`throw`/`try`/`catch`) に触った場合、または `try_get_nttp_context` 周りを変更した場合は、例外なしビルドも確認する。

```sh
cmake --build build --target smoke_wasi_minimal && ./build/test/smoke_wasi_minimal
```

CTRE ベンチ比較経路を触った場合:
```sh
cmake -B build_ctre -DCMAKE_TOOLCHAIN_FILE=$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake -DVCPKG_MANIFEST_FEATURES="tests;benchmarks" -DCMAKE_BUILD_TYPE=Release -DPCREPP_BUILD_BENCHMARKS=ON -DWITH_CTRE=ON
cmake --build build_ctre --parallel && cd build_ctre && ctest --output-on-failure
cd ..
```

## ベンチマーク

`bench/` ディレクトリに Google Benchmark を使用したパフォーマンス計測があります。

```sh
cmake -B build -DVCPKG_MANIFEST_FEATURES="tests;benchmarks" -DPCREPP_BUILD_BENCHMARKS=ON [-DWITH_CTRE=ON] ...
cmake --build build --parallel
./build/bench/bench_main                                           # 全ベンチマーク
./build/bench/bench_main --benchmark_filter="BM_NttpFind|BM_Jit"   # 絞り込み
./build/bench/bench_main --benchmark_filter="BM_Adversarial"       # 敵対的パターンのみ
```

主なベンチマークグループ:
- `BM_NttpFind_*` / `BM_JitFind_*` / `BM_NoJitFind_*` — find (first match) の 3 経路比較
- `BM_NttpFindAll_*` / `BM_JitFindAll_*` / `BM_NoJitFindAll_*` — find_all 比較
- `BM_Adversarial_*` — `(a|aa|aaa)+[b-z]` の敵対的パターン（`WITH_CTRE=ON` 時は `BM_DirectCtre_*` で CTRE 直接呼び出しも計測）

`bench_compare.cpp` は PCRE2 と CTRE の比較データを生成する。公開 API 側への自動委譲は行わないため、比較はベンチマークターゲット内で完結させること。
