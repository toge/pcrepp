# pcrepp v0.2.0 リリースノート

## ハイライト

- **C++23 必須**: `std::expected` を中心とした例外なし API に統一
- **NTTP API の拡充**: `find<Pattern>()` / `find_all<Pattern>()` / `replace` / `split` / `match` などコンパイル時パターン指定 API を整備
- **パフォーマンス改善**: JIT コンパイル、TLS バッファ再利用、NTTP 高速置換経路を追加
- **テスト・検証基盤の強化**: GCC / Clang / MSVC / macOS / Emscripten / WASI 向け CI と consumer smoke test を整備

## 破壊的変更

詳細と移行コード例は [v0.1 → v0.2 マイグレーションガイド](https://github.com/toge/pcrepp/blob/main/docs/migration-v0.1-to-v0.2.md) を参照してください。

- C++ 標準フロアを C++23 に引き上げ（GCC 14+ / Clang 18+ / MSVC 19.36+）
- PCRE2 の最小バージョンを 10.49 に引き上げ（vcpkg manifest では `pcre2 >= 10.50`）
- `pcrepp::find<Pattern>()` と `find_unchecked<Pattern>()` が `std::expected` を返すよう変更
- `pcrepp::find_all<Pattern>()` / `nttp_regex::find_all()` が `std::expected<match_range<...>, std::string>` を返すよう変更（各要素は `match_result`）
- `context::replace(target, callback)` と `replace_unchecked(...)` が `std::expected` を返すよう変更
- `context::split(target, option)` / `split_view(target, option)` が `std::expected` を返すよう変更
- `nttp_regex::match()` が `std::expected` を返すよう変更
- `match_result::operator[](int)` の負値は空の `std::string_view` を返す
- `context::match()` の終端位置検証を手動チェックに変更（JIT + `PCRE2_ENDANCHORED` 非互換対処、動作は従来どおり）
- CMake オプションを `PCREPP_BUILD_TESTS` / `PCREPP_BUILD_BENCHMARKS` に変更（サブプロジェクト時は既定 OFF）。vcpkg のテスト/ベンチ/Glaze 依存は manifest feature (`tests` / `benchmarks` / `glaze`) に分離
- `frozenchars::FrozenString` 同名 NTTP オーバーロードは `PCREPP_ENABLE_FROZENCHARS_NTTP_OVERLOADS` によるオプトイン（既定 0）

## 新規機能

- `find_all(target, option, start)` の `start` 引数
- `split(target, option)` の `option` 引数と遅延評価版 `split_view()`
- `try_get<std::string / std::string_view>()`
- `context::match(target, option)`（`match_result` 不要版）
- `match_result::to_tuple<N>()`
- `std::formatter<nttp_match_result>`
- `nttp_regex::replace / split / split_view`
- NTTP 高速置換 `replace<Pattern, Replacement>()` / `replace_unchecked<Pattern, Replacement>()`
- 置換オプションに PCRE2 定数を直接指定（`PCRE2_SUBSTITUTE_GLOBAL` など）
- `context::capture_count / named_captures / pattern_size / jit_size / options`
- `context::set_*_limit / set_offset_limit`
- `context<UseJIT, JITFlags>` による JIT 制御
- `frozenchars::FrozenString` パターン対応と `PCREPP_ENABLE_FROZENCHARS_NTTP_OVERLOADS`
- UTF-8 自動判定（`compile_utf` / `context_create_utf`）
- Glaze 連携（`WITH_GLAZE` 有効時の `pcrepp_glaze.hpp`）

## パッケージバージョン

- CMake プロジェクトバージョンを `0.2.0` に更新しました。
- `find_package(pcrepp 0.2 CONFIG REQUIRED)` が利用できます。互換性は `SameMinorVersion` のため、`0.x` 系のマイナーバージョン間の破壊的変更を区別します。
