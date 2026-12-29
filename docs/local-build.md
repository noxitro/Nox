# ローカルでのビルド

合否は CI で決める (AGENTS.md の「検証」)。ローカルのビルドは、直しながら確かめる回数を増やすためのもので、CI の代わりにはしない。環境と構成は AGENTS.md の「環境とビルド」を参照。

## エージェントがしてよい範囲

ユーザーのマシンは作業中なので、負荷を抑える。次の範囲なら確認なしで行ってよい。

- MSVC の Debug だけを建てる。ほかの構成と ClangCL は CI に任せる。
- 同時に動かすコンパイルは、論理プロセッサの数の 1/4 までにする。`/m` の数 × `CL_MPCount` が上限になる。下の例は 2 × 4 = 8 個で、32 スレッドのマシン向け。
- 優先度を下げ (`/low`)、終わったらビルドのプロセスを残さない (`/nr:false`)。
- 1 台で同時に走らせるビルドは 1 つだけにする。ほかの `msbuild` / `cl` が動いていたら待つ。
- 何度も直す作業のときだけ使う。ワークツリーの最初の 1 回は全体のビルドになるので、1 回で済む変更は push して CI で確かめる。
- 単体テスト (`kernel_test` / `core_test`) は動かしてよい。`runtime.exe` と UI テストは動かさない (ウィンドウを出し、Editor と同じポートを使うため)。`--headless` が入ったら見直す (`docs/ai-operability.md`)。

```powershell
msbuild runtime\runtime.slnx /p:Configuration=Debug /p:Platform=x64 /p:PlatformToolset=v145 /p:CL_MPCount=4 /m:2 /low /nr:false /v:minimal /nologo
```

テストのプロジェクトは `runtime.slnx` のビルドの後に、`runtime/kernel/test/README.md` の「コマンドラインでのビルド」の手順 (`.github/workflows/ci.yml` の Build test projects と同じ引数) で建てる。そのとき `-m` を外し、上の例の `/p:PlatformToolset=v145 /p:CL_MPCount=4 /m:2 /low /nr:false` を付ける。

この範囲を超えるもの (全構成のビルド、ベンチマークの計測など) は、ユーザーが明示的に頼んだときだけ行う。

## ワークツリーでビルドする

- `OutDir` / `IntDir` は `$(SolutionDir)build\` の下なのでワークツリーごとに独立する。
- vcpkg は環境変数 `NOX_VCPKG_INSTALLED_DIR` でメインのチェックアウトのものを共有できる。
- 生成器のバイナリ (`runtime/bin/`) は `.gitignore` 済みでワークツリーには無いので、ワークツリーで `startup.ps1` を実行して建てる。メインのチェックアウトからコピーすると、ワークツリー側のソースのほうが新しい扱いになり、ビルド時の鮮度検査 (`NoxCheckCodeGenerator`) で止まる。

## マシン固有の設定

このマシンだけに当てはまる指示 (vcpkg のパス、上と違う並列数の上限など) は、リポジトリ直下の `CLAUDE.local.md` に書く。`.gitignore` 済みなのでコミットされないが、そのぶん `git worktree add` したツリーには現れない。ワークツリーで作業するエージェントにも効かせたい指示は `~/.claude/CLAUDE.md` に書く。

## ビルドせずに Editor を動かす

Editor だけを触るときは、CI が main で建てた `runtime.exe` と TypeDB を取ってくれば runtime をビルドしなくてよい。

```powershell
pwsh tools/fetch-runtime/fetch-runtime.ps1                          # Debug
pwsh tools/fetch-runtime/fetch-runtime.ps1 -Configuration Debug,Release
```

- `gh` にログインしている必要がある。取るのは main の最新のアーティファクト `runtime-MSVC-<構成>` (90 日で消える)。
- `runtime/build/runtime/x64/<構成>/` と `runtime/reflection_generated/gen/` に置き、`%TEMP%` の TypeDB ポインタファイルを書き直す。
- 手元の HEAD と runtime 側の入力が main と違えば警告する。そのときは main を取り込むか、runtime を手元でビルドする。
