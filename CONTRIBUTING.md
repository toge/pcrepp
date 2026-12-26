# pcrepp へのコントリビューション

pcrepp へのバグ報告・機能提案・ドキュメント改善・Pull Request を歓迎します。

## Issue の報告

- **バグ報告**: [Bug report テンプレート](https://github.com/toge/pcrepp/issues/new?template=bug_report.yml) を使ってください。再現コード、期待結果、実際の結果、環境（コンパイラ / PCRE2 バージョン / OS）、可能であれば [Compiler Explorer](https://godbolt.org/) の再現リンクを含めてください。
- **機能提案**: [Feature request テンプレート](https://github.com/toge/pcrepp/issues/new?template=feature_request.yml) を使ってください。解決したい課題と提案する API を書いてください。
- **ドキュメント**: [Documentation テンプレート](https://github.com/toge/pcrepp/issues/new?template=documentation.yml) を使ってください。
- セキュリティ上の問題は公開 Issue にせず、[SECURITY.md](SECURITY.md) の手順に従ってください。

## 開発環境

### ビルドとテスト

vcpkg を使う場合、テスト・ベンチマーク用の依存は manifest feature で有効にします。

```sh
cmake -B build -DCMAKE_TOOLCHAIN_FILE=$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake \
  -DVCPKG_MANIFEST_FEATURES=tests
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

`./build.sh` は作者ローカル向けの補助スクリプトです（`~/vm/vcpkg` や `x64-linux-static` triplet を前提とするため、環境に合わせて編集してください）。

主な検証コマンドは [AGENTS.md](AGENTS.md) にまとまっています。変更範囲に応じて以下も確認してください。

- `count_capture_groups` を触った: `[capture_count]` / `[nttp_find]` テスト
- TLS / スレッドを触った: `[tls][stress]` テスト
- 例外なし環境向けコードを触った: `smoke_wasi_minimal` ターゲット
- 依存や CMake オプションを触った: `consumer_smoke`（CI の linux-gcc ジョブで実行）

### コード規約

- C++ 標準は C++23。
- フォーマットは `.clang-format`（LLVM ベース、2 スペース、最大幅 200）に従ってください。
- コメントは日本語で、Doxygen 形式を基本とします。
- 詳細は [AGENTS.md](AGENTS.md) を参照してください。

## Pull Request の進め方

1. Issue または目的を明確にした短い説明を PR に書いてください。
2. 変更は小さく、1 つの目的に集中させてください。無関係なリファクタリングは含めないでください。
3. レビュー前にローカルでビルドとテストを通してください。
4. ユーザー向けの変更は README やドキュメントも更新してください。
5. 破壊的な変更は移行方法を説明してください。

## AI 支援コーディングポリシー

AI ツールの利用自体は歓迎しますが、提出者には以下を求めます。

- **変更内容を理解し説明できること**: PR のすべての行について、なぜ必要かをレビューで説明できるようにしてください。
- **自分でビルド・テストを実行すること**: AI が生成したコードであっても、提出前にローカルでビルドとテストを通してください。
- **差分を最小限に保つこと**: 依頼されていないリファクタリングや機能追加を含めないでください。
- **自信満々だが間違っているコードに注意すること**: ライブラリ API や標準仕様は必ず一次情報（ヘッダー、公式ドキュメント）で確認してください。
- **AI 生成であることを明記すること**: AI を使って生成・編集した場合は、PR 本文にその旨（使用ツールや範囲）を書いてください。レビュー側も確認すべき点が変わります。
- **設計変更の根拠を示すこと**: 「AI がこう言ったから」だけの設計変更は受け入れません。既存の設計には理由があるため、根拠と比較を書いてください。

## 行動規範

お互いに尊重し、親切で建設的なコミュニケーションを心がけてください。バグ報告や初めての PR には感謝し、学習と貢献を歓迎します。
