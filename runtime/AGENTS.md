# runtime/ の規則

`runtime/` だけに当てはまる規則。全体の規則 (最優先ルール、ブランチ、検証、ファイル形式など) はリポジトリ直下の [AGENTS.md](../AGENTS.md) にあり、まだ読んでいなければ先に読む。パスはリポジトリのルートから書く。

## ビルド

### Runtime (C++)

`runtime/runtime.slnx`。

- `PlatformToolset` / `CharacterSet` は `runtime/Directory.Build.props` で一括管理し、vcxproj には書かない (VS のプロパティページで変えると書き戻されるので、その行は消す)。
- `property_sheet/*.props` は `Microsoft.Cpp.props` の後に読まれるため、ツールセットを置いても切り替わらない。コンパイラ・リンカの設定はこちらに置く。

### ReflectionGenerator (C#)

C++ ビルドの前に、`runtime/bin/source` のコード生成器 (CustomTask・ReflectionGenerator・MakeAllIncludeHeader) を建てて `runtime/bin/` に置く必要がある。リポジトリ直下の `startup.ps1` (ダブルクリック用は `startup.bat`) がこれを行い、CI (`setup-nox-build`) も同じスクリプトを呼ぶ。`dotnet build` だけでは `runtime/bin/` へ配置されない。

```powershell
./startup.ps1
```

生成器のソースが配置済みのバイナリより新しいと、`reflection_generated` のビルドがエラー (`NoxCheckCodeGenerator`) で止まる。そのときは `startup.ps1` を実行し直す。

## テストとベンチマーク

- テストは `runtime/core/test/` と `runtime/kernel/test/` (GoogleTest)。reflection / delegate / 型システム / メモリ管理を重点に書く。
- ベンチマークは `runtime/bench/`。1 op あたりの確保回数が予算 (`alloc_budget`) を超えると CI が落ちる。詳細は `runtime/bench/README.md`。

## Runtime (C++) コーディング規約

原則として [Google C++ Style Guide](https://google.github.io/styleguide/cppguide.html) に従う。ただし「最優先ルール」と以下の例外が優先する。

- マクロ: `NOX_` 接頭辞の `UPPER_SNAKE_CASE`
- アサート: `NOX_ASSERT` の式に、副作用のある処理 (ファイルを開く、バッファへ書き込むなど) を書かない。Master では式ごと消えて実行されない。結果を変数で受けてから、その変数を確かめる。

定数は `k_snake_case` / 接頭辞なし `PascalCase` からの移行中。触ったファイルでは `kPascalCase` へ寄せてよいが、無関係な箇所の一括リネームはしない。

型特性 (型から bool・値・型を 1 つ求めるメタ関数) は標準ライブラリと同じ `snake_case` にし、`std::` の型特性と並べて読めるようにする。

- 型特性や concept を新しく作る前に、標準ライブラリ、`kernel/type_traits`、同じモジュールの既存のもので書けないかを確かめる。既存の型特性 1 つで書けるなら、名前を付けずにその場に書く (`std::is_convertible_v<Arg, Response&>` など)。
- 作ってよいのは、既存のものでは書けないか、同じ複合条件を複数の場所で使うときだけ。既存のものの別名や、既存のものを組み合わせれば書けて 1 か所でしか使わないものは作らない。
- bool は `is_xxx_v` / `has_xxx_v`、値は `xxx_v`、型の変換は `xxx_t`。`kPascalCase` の定数規則は当てはめない。
- 構造体で実装するときは `detail::is_xxx` / `detail::xxx` に置き、結果はメンバ `::value` / `::type` で返す (`std::true_type` などを継承してよい)。detail 内の変数テンプレートも `_v` を付ける。
- 利用者に特殊化させる拡張点は、公開の構造体 `is_xxx` のままでよい (`nox::reflection::is_only_attribute`)。
- concept は `PascalCase` (`TupleLike`)。`Enum` / `Class` / `Char` のようにキーワードと衝突する名前があるため。
- 複数のメンバを持つ解析用のクラス (`detail::FunctionSignature` など) は通常のクラスとして `PascalCase`。メンバ型 (`ResultType` / `ClassType` など) も `PascalCase` で、bool のメンバは `is_xxx`。

### 例外 (既存コードに合わせ、Google と異なる)

- 列挙子は接頭辞なしの `PascalCase` (`Stage::Update`)。
- インデントはタブ。名前空間の中も 1 段字下げする。
- 波括弧は独立行 (Allman)。
- インクルードガードは `#pragma once`。
- 拡張子は `.h` / `.cpp`。
- C++23 の機能を使う。C++26 の機能も、MSVC と ClangCL の両方が対応したものは使う。
- 固定幅の整数は `nox::uint32` や `nox::int64` などの別名で書く。
- 確保する標準のコンテナは `nox::Vector` や `nox::UnorderedMap` などの別名で書く (テストとベンチマークを除く)。
- 行長の上限は設けない (目安 120 桁)。
- コメントは日本語の Doxygen 形式 (`/// @brief` など) でよい。
- 前方宣言を積極的に使う (次の節)。

### 前方宣言

ヘッダに書いた include は、そのヘッダを読む全ての翻訳単位のビルド時間に効く。同じプロジェクトの型は、前方宣言で足りるなら include せず、前方宣言する。

- ヘッダで include してよいのは、そのヘッダが定義の中身を使うときだけ。基底クラス、値で持つメンバ、inline 関数の本体で中身に触る型、マクロ・concept・別名など。
- ポインタや参照のメンバ、関数の宣言の引数と戻り値 (値渡しも含む) は、前方宣言で足りる。enum も、基底型を書けば前方宣言できる (`enum class ComponentId : nox::uint16;`)。
- 定義は、使う `.cpp` で include する。ほかのヘッダが連鎖して読み込むものに頼らない。
- 前方宣言で済ませるために、毎フレーム通る inline 関数を `.cpp` へ移さない。実行時の性能を優先する。
- テンプレートの中でも、型引数に依らない式 (`world.GetService<T>()` の `world` など) は、書いた所で定義が要る。その部分を普通の関数に切り出し、ヘッダには宣言だけを置く (`nox::detail::FindService`)。
- リフレクションの生成コードは、メンバ関数の引数などの定義を要求する。前方宣言に変えた型のヘッダは、プロジェクトの代表ヘッダ (`core.h` など) から、Master でも読めるように載せる。
- 標準ライブラリの型と、依存先のプロジェクトの型 (代表ヘッダから PCH に入っている) は、前方宣言しない。
- 使わなくなった include は消す。

### 他プロジェクトのヘッダのインクルード

依存先のプロジェクト (kernel / reflection / core / render / sound など) は、C# のプロジェクト参照のように「参照したら全部見える」ものとして扱う。依存はファイル単位ではなくプロジェクト単位で管理する。各 module の作業者が、依存先のどのヘッダが要るかを都度意識しなくて済むようにするためと、依存先のプロジェクトが増えたときに、それを使う全ファイルへ include を書き足さずに済むようにするため。Google の「使うものを直接 include する」方針より優先する。

- 依存先は、その代表ヘッダ (`kernel/kernel.h`、`reflection/reflection.h`、`core/core.h` など) だけを、各プロジェクトの `pch.h` から include する。個別のヘッダ (`kernel/vector.h` など) やサブフォルダ (`kernel/memory/` など) は直接 include しない。代表ヘッダも `pch.h` 以外 (ヘッダや `.cpp`) からは include しない。
- 依存先に、外から使いたいのに代表ヘッダに載っていないものがあれば、個別に include せず代表ヘッダへ足す。
- テストプロジェクト (`core_test` など) も同じ。テスト対象の内部ヘッダが要るときも、個別に include せず対象の代表ヘッダへ足す。
- 標準ライブラリも kernel の一部として扱い、kernel 以外のプロジェクトは標準ヘッダ (`<span>` など) を直接 include しない。要るものが足りなければ `kernel.h` の「標準ライブラリ」の一覧へ足す。MSVC の標準ライブラリが連鎖して読み込むものに頼らず、使うものは一覧に明示する (libstdc++ / libc++ では連鎖の範囲が違い、移植時にコンパイルエラーになる)。
- kernel の中は、従来どおり使う標準ヘッダと kernel のヘッダを直接 include する。
- 例外は OS の API を包むヘッダ (`kernel/win64_api.h` / `kernel/win64_socket.h`) と、OS・外部ライブラリのヘッダ (`<d3d12.h>`、`<gtest/gtest.h>` など)。
- 例外は PCH を使わない翻訳単位 (`test_support/test_new_delete.cpp`)。必要な標準ヘッダを直接 include する。
- 例外は ReflectionGenerator の解析の起点 `reflection_generated/reflect.cpp` と `reflection_generated_test/reflect.cpp`。PCH なしで単独で解析されるので、代表ヘッダを直接 include する。同じプロジェクトの `pch.h` も、生成コードが `pch.h` しか見ないので、解析の起点と同じもの (`reflection/reflection_generated_register.h`、テスト版は `core/test/test_types.h`) を直接 include する。
- プロジェクト内のヘッダ同士 (core の中で `archetype.h` を読むなど) は、定義が要るものだけを直接 include する (「前方宣言」の節)。

### module のプロジェクト

`runtime/modules` の module は `tools/new-module.ps1` で作る (使い方は README の「module の追加」)。名前と中身の対応は次のとおりで、手で作るときも合わせる。

- フォルダとプロジェクトは `modules/<名前>/<名前>.vcxproj`。ある module のフォルダの中に別の module を置かない (`render.mesh` は `modules/render.mesh/`)。
- 名前空間は名前の最初の区切りだけで決める (`render.mesh` も `nox::render`)。型の完全修飾名は保存データに載るので、プロジェクトの分け方を変えても名前が変わらないようにする。
- 代表ヘッダは `<名前>.h` (`render.mesh.h`)。ReflectionGenerator が vcxproj のパスから求めて include するので、別の名前にしない。
- module クラスは最後の区切りを PascalCase にして `Module` を付ける (`MeshModule`)。同じ名前空間に複数の module が入るので、`Module` だけの名前にしない。
- 同じ名前空間に複数のプロジェクトが入るので、`.cpp` の中だけで使うものは無名名前空間に置く。複数のファイルで共有する内部実装の名前が、別のプロジェクトと重ならないようにする (同名の inline 関数やクラスは ODR 違反になり、リンカーが黙ってどちらかを選ぶ)。

### Reflection / 属性マクロ

属性を付けるマクロには、検査なしの `NOX_ATTR` と、属性の型を `static_assert` で確かめる `NOX_ATTR_TYPE` (型用) / `NOX_ATTR_DECLARE` (型以外の宣言用) がある。`NOX_ATTR_DECLARE` はメンバ変数・メンバ関数に加え、グローバル変数・グローバル関数にも付く。名前空間や関数の引数など、前に `static_assert` を置けない所には `NOX_ATTR` を使う。ReflectionGenerator は名前空間・変数・関数・引数の属性も読むので、直すときも属性を型専用として扱わない。

ReflectionGenerator が扱えない型があっても、原則として `#if !NOX_REFLECTION_GENERATOR` で解析から外さない。型の書き方を変えるか、生成器を直す。

### ECS の型の置き場所と書き方

- 名前空間は「モジュール → 種類」の順にする。core は `nox` 直下 (`nox::components` / `nox::services` / `nox::systems` / `nox::entity_logics`)、ほかのモジュールは `nox::render::components` のように置く。
- 型名に種類を表す語 (`Service` / `System` / `Logic`) は付けず、種類は名前空間だけで表す (`nox::systems::Camera`)。型名を文字列で出す所 (Editor・ログ・プロファイラ) は完全修飾名を使う。種類の名前空間を 2 つ以上同時に `using namespace` しない。ヘッダでは `using namespace` しない (名前空間の別名は可)。
- 型の完全修飾名は保存データと Editor の通信に使うので、原則として変えない (旧名を読み替える仕組みができるまでは、保存データに載った後には変えられない)。
- Component / EntitySystem / EntityLogic は、テンプレートの `nox::Component<T>` / `nox::EntitySystem<T, Options...>` / `nox::EntityLogic<T, Options...>` を継承する。テンプレートでない基底 (`IComponentData` / `EntitySystemBase` / `EntityLogicBase`) は `nox::detail` に置き、Component の基底を直接継承しない。Service の基底 (`ServiceBase`) も `nox::detail` にあるが、Service の書き方はまだ決めていない (`docs/runtime-ecs.md` §1、§10)。EntitySystem / EntityLogic / Service の基底は共通の印 `nox::detail::UpdaterNodeOwnerBase` を継承し、`RunAfter` / `RunBefore` の相手は登録する翻訳単位で `nox::concepts::OrderTarget` を確かめる。
- EntitySystem のメソッドは static の `OnUpdate` / `OnAdd` / `OnRemove` だけで、インスタンスは作れない。オプション (`RequireComponents` / `ExcludeComponents` / `RunAfter` / `RunBefore`) は基底のテンプレート引数に順番自由で並べる。
- EntityLogic のメソッドは、自由な名前のメンバ関数を、public で static の `GetNodeDescriptor()` が返す `node_descriptor_v<...>` に `Register<&T::Method, Trigger, Options...>` で並べて登録する。オプションは基底と `Register` の両方に書ける (Add / Remove の `Register` には Query を変えるオプションを書けない)。別々に登録したメソッドの間に順番の保証はない。
- メソッドの中で使うもの (Component、Service、`EntityCommands&` など) は引数で受け取り、オプションにしない。
- 利用者の System / Logic は全て Update の区間で動く (区間を選ぶ書き方は無い)。
- 詳細と決めた理由は `docs/runtime-ecs.md`。まだ実装していないこと (並列の実行、フレームの区間の分割など) は同じ文書の冒頭にまとめてあるが、全部ではないので、規則が実装済みかはコードで確かめる。
