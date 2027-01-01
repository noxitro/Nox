## 最優先ルール

- CPU/メモリ性能を最優先する。設計・実装・レビューでは常に実行時コストで判断する。
- ヒープ確保は可能な限り撤廃する。必要な場合も回数・寿命・配置を厳密に管理し、連続フレーム中の不要な確保を避ける。
- Runtime (C++) は例外を使わない。エラーは戻り値・アサート・ログで明示的に扱う。

## 言語

- PRやコードレビューなどは日本語で書く

## 指示ファイルの分け方

このファイルにはリポジトリ全体の規則だけを置く。次の作業では、始める前に対応するファイルも読む (下のフォルダの指示を自動で読まないツールがあるため)。

| 作業 | 読むファイル |
| --- | --- |
| `runtime/` の設計・実装・レビュー (C++ の規約、Reflection、ECS、module、ビルド) | `runtime/AGENTS.md` |
| `Editor/` の設計・実装・レビュー (ViewModel、WPF テーマ、ビルド) | `Editor/AGENTS.md` |
| C# を書く・レビューする (`Editor/` と、生成器の `runtime/bin/source`) | `docs/csharp-coding-rules.md` |
| 生成器 (`runtime/bin/source`) や CI を変える、CI の結果を読む | `docs/ci.md` |
| ローカルでビルド・テストする | `docs/local-build.md` |

- 規則は 1 か所だけに書く。片方のフォルダだけの規則はそのフォルダの `AGENTS.md` に、手順や仕組みの説明は `docs/` に置く。
- `AGENTS.md` を足すときは、同じフォルダに中身が `@AGENTS.md` だけの `CLAUDE.md` も置く (Claude Code は、ルートに `CLAUDE.md` があると、下のフォルダの `AGENTS.md` だけでは読まない)。日次レポートのレビューにも使うなら、`.github/scripts/dev-report.py` の `RULE_FILES` に足す。

## 作業ルール(エージェント共通)

### ブランチ

長命なブランチは `main` 1 本だけにする (作業ブランチと併存させて、同じ内容が別 SHA で二重に積まれた事故があった)。

- エージェントは `work/<タスク名>` を切り (セッション側で作業ブランチが指定されている場合はそれに従う)、検証が通ったら PR を作って止める。`main` への取り込み (PR のマージ) はユーザーが行う。「進めて」「再開して」などは取り込みの許可ではない。
- ユーザーは `main` へ直接コミットし、実験だけ `user/<topic>` を切る。
- **`main` への force-push は禁止。** ユーザーのコミットが失われる。

`main` はルールセットで守っている。PR 必須 (承認は不要。必須チェックは `CI gate` / Secret scan / File format。回避できるのはリポジトリ管理者 = ユーザーだけ) で、削除と force-push は誰もできない。手元のエージェントは GitHub App (`noxitro-claude[bot]`) の身元で push と PR 作成をするので、`main` へ直接 push できない。承認が要らないので、必須チェックが通った PR はエージェントの身元でもマージできてしまう。マージしないことは上の規則で守る。ユーザーの身元で動くエージェント (クラウドのセッションなど) は PR 必須も回避できるので、同じく上の規則を守る。

### ワークツリー

**ユーザーのマシンでは、エージェントはメインのチェックアウトで編集しない** (Visual Studio のファイルロックで長時間止まった実績がある)。`git worktree add` で専用のツリーを作って編集・コミットし、メインで行うのは git 操作 (commit / merge / push) だけにする。着手時に触るファイルを宣言すると衝突を避けられる。

### 検証

**合否は CI で決める。** ローカルでは、直しながら確かめるための差分ビルドと単体テストだけを、並列数を絞って行ってよい (ユーザーのマシンの負荷を抑えるため)。規則と手順は `docs/local-build.md` に従う。

- 作業ブランチを push すると CI (`.github/workflows/ci.yml`) がビルド・テスト・`runtime.exe` の起動確認を走らせる。構成の詳細は `ci.yml` 冒頭のコメント。作業ブランチ (`work/*` またはセッションで指定されたブランチ。`main` は含まない) の push は確認なしでよい。`.github` 以下を変えると Workflow lint (actionlint / ruff) も走る。
- 落ちたらログ (`gh run view <run-id> --log-failed` など) を読み、直して push し直す。
- CI がどのジョブを飛ばすか、生成器を変えたときの差分の確かめ方、必須チェックの構成は `docs/ci.md`。生成器を変えたら、出た差分が意図したものかを読んで確かめ、PR に書く。

### main へ入れる条件

- CIビルド成功 (エラー 0)
- 全テストが PASS
- File format の検査が通る
- `runtime.exe` がクラッシュせず起動・終了する (CI が全構成で確かめる)
- `git status` に意図しない変更がない

ClangCL は必須ゲート。MSVC が見逃す非適合を実際に拾っているので、落ちたら原因を直す。`continue-on-error` で回避しない。

### 外部資料の名前を書かない

コード・コメント・ドキュメント・コミットメッセージ・PR に、参考にした外部資料 (発表・書籍・記事・他社の製品や設計) の名前を書かない。「〇〇式」「〇〇の規則そのまま」のような出典の明示も同じ。設計の説明は資料名を出さずに自分の言葉で書く。

- 禁止する名前は共通の git フック (`noxitro/github-templates` の `git-hooks/external-names.sha256`) にハッシュで置いてあり、フック (commit-msg / pre-commit / pre-push) と CI の Secret scan が検査する。
- 新しく避けたい名前が出たら `python3 ~/.config/nox/github-templates/git-hooks/check-external-names.py --hash '<名前>'` の出力を github-templates の `external-names.sha256` に追記する (PR で入れる)。名前そのものはコメントにも書かない。
- 公開しない固有名詞など、リポジトリにハッシュでも置かない名前は手元の非公開リスト (`~/.config/nox/private-names.sha256`) にあり、フックが `[PRIVATE-NAME]` で止める。止まったら、その語を消して書き直す (リストの中身を調べたり、該当語を推測して書いたりしない)。
- 手元の資料は `docs/references/local/` (`.gitignore` 済み) に置き、コミットしない。

### ファイル形式

文字コードは BOM なしの UTF-8 に統一している。改行コード (CRLF / LF) はファイルごとに混在している。**書き換えるときは改行コードを元の形式のまま保つ。**

- 例外 (BOM 付き) は PowerShell スクリプトなど。一覧と理由は `.github/scripts/bom_policy.py` (`.editorconfig` と揃えてある)。
- VS がプロジェクトファイルを保存し直したときなどに BOM が付いたら、`python3 .github/scripts/strip-bom.py <パス>` で外す。
- 変更後は `git diff --stat` の行数が実際の編集量と釣り合うか確かめる。
- 手元では `python3 .github/scripts/check-file-format.py --base origin/main` で確かめられる (CI の File format と同じ検査)。壊したら、直すコミットを足せば通る。
- 意図して形式を変えるときは、コミットメッセージに `Format-Change: <パス or glob>` の行を書く。

## 環境とビルド

現在は Windows のみ実装済み (Linux / Android / macOS ではまだビルド・実行できない)。Runtime は Linux / Android / macOS への対応を予定しているので、Windows 専用を前提にした設計をしない。POSIX の API (BSD ソケット、pthread、ファイル記述子など) も共通の前提にせず、OS 固有の型やヘッダーは実装ファイルに閉じ込め、公開ヘッダーへ持ち込まない。OS の機能の初期化は、設定とメモリをアプリから渡せる形にする。

配信やオンライン機能のプラットフォーム (Steam など) との連携は、OS の抽象化とは別の層 (`network` モジュールなど) で扱う。

ビルドには Visual Studio (C++ ワークロード) と .NET SDK を使う。

## AI とヘッドレスの操作環境

AI エージェントとの開発で最大限の効果を発揮することを、性能と並ぶエンジンのコンセプトに置く。両立しないときは「最優先ルール」の性能を優先する。そのために、人間の Editor と AI エージェントが、同じ操作口から同じことをでき、結果を機械的に確かめられるようにする。設計・理由・作る順番は `docs/ai-operability.md` (まだ実装していない)。機能を足すときは次を守る。

- 新しい操作は、画面なしでも呼べる形で作る。ViewModel の中だけで完結させない。
- 人の操作を待つ処理 (ダイアログや入力待ち) を runtime に足さない。
- ウィンドウや GPU が無いと動かない処理を core に足さない。
- シミュレーションの結果を、実時間・種の決まらない乱数・スレッドの速さ・アドレスの並びに依存させない。
- 操作や検証のための機能は `NOX_DEVELOP` の中に置き、Master に残さない。runtime に JSON の読み書きを入れない。

## Editor / Runtime の構成

- Editor と Runtime は別プロセスで、TCP/IP で同期する。Runtime がクラッシュしても Editor の編集状態を壊さない設計を優先する。
- 通信は共通のバイナリプロトコルに集約し、Query / Response と RemoteObject 同期を基本単位にする。
- RemoteInstanceId は、Editor 側で作った RemoteObject が正、Runtime 側で作ったものが負。
- Editor 上の RuntimeObject は Runtime インスタンスの仮想表現で、必要なときに `Sync` を明示的に呼んで Runtime 側へ実体化・同期する。
- 自動同期・モニター同期は通信と CPU のコストが高いので、Inspector 表示中など必要な範囲に限る。連続フレーム中の不要な送信も避ける。
