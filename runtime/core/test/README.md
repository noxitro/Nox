# core_test

`core` / `reflection` / `reflection_generated_test` に依存する GoogleTest スイート。

## 配置

テスト対象のモジュール配下に置いてある（`runtime/core/test/`）。`kernel` 側も
同じ規則で `runtime/kernel/test/`。ユニットテストを対象コードと同居させるのは
Chromium のスタイルガイドと Pitchfork Layout の Merged Test Placement に沿った形。

かつては隣に `runtime/core/test_support/` があり、`core.vcxproj` が
旧 `NOX_ASSERT` ベースのセルフテスト本体を core 本体へ混ぜてビルドしていた
（`runtime.exe` の起動時に一部が走っていた）。起動時テストは廃止し、
中身はすべてこのディレクトリへ移してある。リフレクション生成器に見せる
テスト用型（`test_types.h` 系）も同様にここにある。

## kernel_test と分けてある理由

依存の向きが逆になるため。`kernel` は最下層で、`core` は
`kernel` + `reflection` の上に乗っている。`kernel_test` に core のテストを足すと、
kernel の単体テストがエンジン全部とコード生成器を引きずることになる。

- `kernel_test` … `kernel.vcxproj` だけを参照する。生成器は動かない。
- `core_test`   … `kernel` / `reflection` / `core` / `reflection_generated_test` を参照する。
  リフレクションの getter / setter は **生成コードを実際に走らせないと検証できない**ので、
  こちらはビルド時に `ReflectionGenerator.exe` が動く。

どちらも `runtime/runtime.slnx` の `tests` フォルダに入っている
（かつて分けていた `runtime_test.slnx` を統合した経緯は `kernel/test/README.md` を参照）。

## 中身

| ファイル | 内容 |
|---|---|
| `main.cpp` | エントリポイント。`nox::memory::Initialize` → `nox::reflection::Initialize` の順で初期化してから `RUN_ALL_TESTS()` |
| `test_new_delete.cpp` | gtest の DLL とヒープを揃えるための標準 `operator new` / `delete`（`kernel/test/README.md` の説明と同じ理由。これが無いと `main` 到達前に落ちる） |
| `core_self_test.cpp` | 同ディレクトリの `NOX_ASSERT` ベースのセルフテスト（`delegate_test.cpp` / `job_system_test.cpp` / `test_reflection.cpp`）を gtest のケースとして走らせる |
| `reflection_variable_test.cpp` | `nox::reflection::VariableInfo` の getter / setter / アドレス取得の回帰テスト |
| `reflection_function_test.cpp` | `nox::reflection::FunctionInfo` の呼び出しと `ClassInfo::GetConstructor` の、引数のチェックの回帰テスト |
| `reflection_derived_class_test.cpp` | `nox::reflection::ForeachDerivedClassInfoList` が、派生クラスを漏れも重複もなく列挙することの検証 |
| `exit_after_frames_test.cpp` | `--exit-after-frames=N` の解析規則の検証 |
| `editor_remote_query_test.cpp` | `nox::dev::editor_remote::Query<T>` が、`GetExecuteHandler()` の返すラムダの引数 (自分自身・Service・応答) を型から解決することの検証 |
| `world_service_test.cpp` | `nox::World` が Service を生成し、Init / Update / Terminate を決まった順に呼ぶことの検証 |
| `garbage_collector_test.cpp` | 参照が無くなった `nox::Object` を、`GarbageCollector` がちょうど 1 度だけ破棄することの検証 (また参照されたとき、`Init` の前と `Terminate` の途中・後に手放したとき、複数のスレッドから参照・手放しをしたとき) |
| `world_entity_test.cpp` | entity の生成・破棄と、Component の追加・削除 (中身の引き継ぎ、Chunk をまたぐ行の入れ替え、古いハンドル) の検証 |
| `world_system_test.cpp` | `EntitySystem` / `EntityLogic` の実行、Add / Remove の呼び方、`EntityCommands` の反映、毎 tick の確保 0 の検証 |
| `world_random_test.cpp` | 決まった乱数で付け外し・生成・破棄を繰り返し、単純なモデルと同じ中身になることと、Add / Remove が対で呼ばれることの検証 |
| `updater_graph_order_test.cpp` | `RunAfter` / `RunBefore` による実行順と、循環・相手の登録漏れの検出の検証 |
| `world_test_module.h` | 上のテストが、使う型だけを登録するための module |

## リフレクションのテスト用型について

`reflection_variable_test.cpp` が使う型は
`runtime/core/test/reflection_variable_test_types.h`、
`reflection_derived_class_test.cpp` が使う型は
`runtime/core/test/reflection_derived_class_test_types.h` にある。

リフレクション生成器は解析の起点 (`reflect.cpp`) から辿れる型しか見ない。
テスト専用の型は集約ヘッダ `core/test/test_types.h` に載せ、テスト用の生成プロジェクト
`reflection_generated_test` の `reflect.cpp` と `pch.h` からだけ include する (全構成)。

本体の `reflection_generated` (`runtime.exe` がリンクする) からは見せない。
見せると `runtime.exe` がテスト用の System / Logic を購読し、毎フレームの更新に乗せてしまう。
`core_test` は本体の代わりに `reflection_generated_test` をリンクする。
詳細は `runtime/reflection_generated_test/README.md`。

## ビルドと実行

`core_test` と `reflection_generated_test` は `runtime.slnx` の既定のビルドから外してある
(`<Build Project="false" />`)。ソリューションを建てた後、`reflection_generated_test` → `core_test` の順に建てる
(CI の Build test projects と同じ手順。コマンドとプロパティの渡し方は `kernel/test/README.md` の「コマンドラインでのビルド」)。
Master を含む全構成で建てられる。
Visual Studio では `reflection_generated_test` を先に右クリックでビルドする (依存先としては建たないことがある。`runtime/reflection_generated_test/README.md`)。

```cmd
build\runtime\x64\Debug\core_test.exe
```

`main` が `nox::reflection::Initialize()` を呼ぶので、
`reflection_generated_test` がリンクされていないと生成コードの登録関数が無く、
`FindClassInfo` が全部 `nullptr` を返して落ちる。
