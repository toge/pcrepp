# pcrepp v0.2.0 リリースノート

## ハイライト

- **C++23 必須**: `std::expected` を中心とした例外なし API に統一
- **NTTP API の拡充**: `find<Pattern>()` / `find_all<Pattern>()` / `replace` / `split` / `match` などコンパイル時パターン指定 API を整備
- **パフォーマンス改善**: JIT コンパイル、TLS バッファ再利用、NTTP 高速置換経路を追加
- **テスト・検証基盤の強化**: GCC / Clang / MSVC / macOS / Emscripten / WASI 向け CI と consumer smoke test を整備

## 破壊的変更

詳細と移行コード例は [`docs/migration-v0.1-to-v0.2.md`](migration-v0.1-to-v0.2.md) を参照してください。

- C++ 標準フロアを C++23 に引き上げ（GCC 14+ / Clang 18+ / MSVC 19.36+）
- `pcrepp::find<Pattern>()` と `find_unchecked<Pattern>()` が `std::expected` を返すよう変更
- `context::replace(target, callback)` と `replace_unchecked(...)` が `std::expected` を返すよう変更
- `nttp_regex::match()` が `std::expected` を返すよう変更
- `match_result::operator[](int)` の負値は空の `std::string_view` を返す
- `context::match()` の終端位置検証を手動チェックに変更（JIT + `PCRE2_ENDANCHORED` 非互換対処、動作は従来どおり）

## 新規機能

- `find_all(target, option, start)` の `start` 引数
- `split(target, option)` の `option` 引数と遅延評価版 `split_view()`
- `try_get<std::string / std::string_view>()`
- `context::match(target, option)`（`match_result` 不要版）
- `match_result::to_tuple<N>()`
- `std::formatter<nttp_match_result>`
- `nttp_regex::replace / split`
- 置換オプションに PCRE2 定数を直接指定（`PCRE2_SUBSTITUTE_GLOBAL` など）
- `context::capture_count / named_captures / pattern_size / jit_size / options`
- `context::set_*_limit / set_offset_limit`
- `context<UseJIT, JITFlags>` による JIT 制御
- `frozenchars::FrozenString` パターン対応と `PCREPP_ENABLE_FROZENCHARS_NTTP_OVERLOADS`
- UTF-8 自動判定（`compile_utf` / `context_create_utf`）

## パッケージバージョン

- CMake プロジェクトバージョンを `0.2.0` に更新しました。
- `find_package(pcrepp 0.2 CONFIG REQUIRED)` が利用できます。
