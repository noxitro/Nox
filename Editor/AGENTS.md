# Editor/ の規則

`Editor/` だけに当てはまる規則。全体の規則 (最優先ルール、ブランチ、検証、ファイル形式など) はリポジトリ直下の [AGENTS.md](../AGENTS.md) にあり、まだ読んでいなければ先に読む。パスはリポジトリのルートから書く。

C# の書き方、プロジェクトの分け方、失敗の伝え方は [docs/csharp-coding-rules.md](../docs/csharp-coding-rules.md) にある。コードを書く前に読む。

## ビルド

### Editor (WPF)

`Editor/Studio.slnx`。

```powershell
dotnet build Editor/Studio.Wpf/Studio.Wpf.csproj
dotnet build Editor/Studio.slnx
```

AvalonDock は `Dirkster.AvalonDock` (名前空間 `AvalonDock`) を使う。Xceed 版の名前空間 (`Xceed.Wpf.AvalonDock`) やコンポーネントは使わない。

## テスト

- Editor の見た目や操作は UI テストで拾いきれないので、Windows 上で手動確認する。

## ViewModel / コマンド規約

- ViewModel の基底は `NoxUI.ViewModelBase`、コマンドは `NoxUI.ViewModelCommand`。ViewModel でない通知オブジェクト (サービス等) の基底は `NoxUI.ObservableBase`。
- CommunityToolkit.Mvvm への依存は NoxUI に閉じ込め、他のプロジェクトから `CommunityToolkit.*` を直接参照しない。
- DI は `Microsoft.Extensions.DependencyInjection`。登録は `App.ConfigureServices` と各 `Core.UI.EntryBase.RegisterTypes`、View と ViewModel の結線は `noxui:ViewModelLocator.AutoWireViewModel="True"` (規約: `Views.X` → `ViewModels.XViewModel`)。
- `NoxUI.ServiceLocator` は XAML 生成の View と引数なしコンストラクタが要る場所だけで使う。コンストラクタ注入で済むところでは使わない。

## WPF テーマ適用規約

- メニュー、コンテキストメニュー、ポップアップ、ツールチップ、ドロップダウンを含む可視 UI のすべてにテーマを当て、WPF 既定色へ落とさない。
- 色は必ず `Nox.Brush.*` への `DynamicResource` で指定する (背景・境界線・前景色・ホバー・選択状態)。View / Control で色値 (`#RRGGBB` など) を直書きしたり `SolidColorBrush` を生成したりしない。ViewModel / code-behind でも `SystemColors.*Brush`・`Brushes.*`・`new SolidColorBrush(...)` で UI 色を返さない。
- 例外: `Themes/*.xaml` などテーマ定義ファイルでの `Color` / `SolidColorBrush` リソース定義。
- `ContextMenu` などポップアップ系は、ポップアップ側のリソーススコープで `SystemColors.*BrushKey` を明示的に上書きする (白いシステム既定色へ戻るのを防ぐ)。
- `ToolTip` / `ComboBox` / `ContextMenu` / `MenuItem` / `TreeViewItem` など既定テンプレートに戻りやすいコントロールは、グローバルまたは既存のテーマスタイルを `BasedOn` で継承する。`MenuItem` を既定テンプレートのまま足さない。
