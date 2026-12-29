// Copyright (c) 2023-2026 noxitro
// SPDX-License-Identifier: MIT

using System.Diagnostics;
using System.Drawing;
using System.Reflection;
using System.Runtime.Serialization;
using System.Text.Json;
using FlaUI.Core;
using FlaUI.Core.AutomationElements;
using FlaUI.Core.Definitions;
using FlaUI.Core.Tools;
using FlaUI.UIA3;
using Xunit;

[assembly: CollectionBehavior(DisableTestParallelization = true)]

namespace Studio.Wpf.UITests;

public sealed class EditorSmokeTests
{
	private static readonly TimeSpan UiTimeout = TimeSpan.FromSeconds(20);

	/// <summary>
	/// Editor を起動してから、メインウィンドウが UI Automation から見えるまで待つ上限。
	/// </summary>
	/// <remarks>
	/// Editor は起動時に約 150MB の RuntimeTypeDB を読む。OS のファイルキャッシュが空の CI ランナーでは、
	/// UI 操作を待つ <see cref="UiTimeout"/> より長くかかりうるので分けてある。
	/// </remarks>
	private static readonly TimeSpan LaunchTimeout = TimeSpan.FromSeconds(60);

	/// <summary>
	/// メインウィンドウを 1 回問い合わせるときの上限。
	/// </summary>
	/// <remarks>
	/// Application.GetMainWindow は待ち時間を渡さないと、ハンドルが出来るまで無限に待つ。
	/// 1 回は短く切り、全体の上限は <see cref="LaunchTimeout"/> で決める。
	/// </remarks>
	private static readonly TimeSpan MainWindowProbeTimeout = TimeSpan.FromSeconds(1);

	[Fact]
	public void EditorLaunchesWithMainPanelsAndGeneratesAssetMeta()
	{
		using TestWorkspace workspace = TestWorkspace.Create();
		workspace.WriteAsset("SmokeAsset.txt", "Nox UI smoke asset");

		using EditorApp editor = EditorApp.Launch(workspace.RootPath);

		Assert.NotNull(FindByAutomationId(editor.MainWindow, "NoxStudio.RuntimeControlView"));
		Assert.NotNull(FindByAutomationId(editor.MainWindow, "NoxStudio.Hierarchy.Tree"));
		Assert.NotNull(FindByAutomationId(editor.MainWindow, "NoxStudio.AssetBrowser.SearchBox"));
		Assert.NotNull(FindByAutomationId(editor.MainWindow, "NoxStudio.AssetBrowser.AssetList"));
		Assert.NotNull(FindByAutomationId(editor.MainWindow, "NoxStudio.Inspector.ComponentTree"));
		Assert.NotNull(FindByAutomationId(editor.MainWindow, "NoxStudio.Trace.LevelFilter"));
		Assert.NotNull(FindByAutomationId(editor.MainWindow, "NoxStudio.Trace.ChannelTabs"));
		Assert.NotNull(FindByAutomationId(editor.MainWindow, "NoxStudio.Trace.SearchBox"));
		Assert.NotNull(FindByAutomationId(editor.MainWindow, "NoxStudio.Trace.List"));
		WaitForDescendantByName(editor.MainWindow, "File").Click();
		Assert.NotNull(FindDesktopByAutomationId(editor, "NoxStudio.File.NewScene"));
		Assert.NotNull(FindDesktopByAutomationId(editor, "NoxStudio.File.SaveScene"));
		Assert.NotNull(FindDesktopByAutomationId(editor, "NoxStudio.File.SaveAs"));
		editor.MainWindow.Click();

		string metaPath = workspace.GetAssetPath("SmokeAsset.txt.meta");
		string metaJson = ReadJsonFileWhenReady(metaPath, "Expected asset meta file to be generated");
		Assert.Contains("\"Guid\"", metaJson, StringComparison.Ordinal);
		Assert.DoesNotContain("\"Kind\"", metaJson, StringComparison.Ordinal);
		Assert.Contains("\"Importer\": \"TextImporter\"", metaJson, StringComparison.Ordinal);
	}

	[Fact]
	public void PrimaryControlsExposeAccessibleNames()
	{
		using TestWorkspace workspace = TestWorkspace.Create();
		using EditorApp editor = EditorApp.Launch(workspace.RootPath);

		Assert.Equal("Search hierarchy", FindByAutomationId(editor.MainWindow, "NoxStudio.Hierarchy.SearchBox").Name);
		Assert.Equal("Inspector synchronization interval", FindByAutomationId(editor.MainWindow, "NoxStudio.Hierarchy.AutoSyncInterval").Name);
		Assert.Equal("Search assets", FindByAutomationId(editor.MainWindow, "NoxStudio.AssetBrowser.SearchBox").Name);
		Assert.Equal("Asset view mode", FindByAutomationId(editor.MainWindow, "NoxStudio.AssetBrowser.ViewModeCombo").Name);
		Assert.Equal("Trace level filter", FindByAutomationId(editor.MainWindow, "NoxStudio.Trace.LevelFilter").Name);
		Assert.Equal("Search trace", FindByAutomationId(editor.MainWindow, "NoxStudio.Trace.SearchBox").Name);
		FindByAutomationId(editor.MainWindow, "NoxStudio.Trace.SearchBox").AsTextBox().Text = "impeccable-no-matching-trace";
		Assert.Equal(
			"No trace entries match the current filters.",
			FindByAutomationId(editor.MainWindow, "NoxStudio.Trace.EmptyState").Name);
	}

	[Fact]
	public void HierarchyDeleteCanBeCancelled()
	{
		using TestWorkspace workspace = TestWorkspace.Create();
		using EditorApp editor = EditorApp.Launch(workspace.RootPath);

		AutomationElement hierarchyTree = FindByAutomationId(editor.MainWindow, "NoxStudio.Hierarchy.Tree");
		AutomationElement camera = WaitForDescendantByName(hierarchyTree, "Main Camera");
		camera.Click();
		FlaUI.Core.Input.Keyboard.Press(FlaUI.Core.WindowsAPI.VirtualKeyShort.DELETE);

		Assert.NotNull(WaitForDesktopElementByName(editor, "Delete hierarchy node"));
		WaitForDesktopElementByName(editor, "No").Click();

		Assert.NotNull(WaitForDescendantByName(hierarchyTree, "Main Camera"));
	}

	[Theory]
	[InlineData(System.Windows.MessageBoxButton.OK, "OK", System.Windows.MessageBoxResult.OK)]
	[InlineData(System.Windows.MessageBoxButton.OKCancel, "OK", System.Windows.MessageBoxResult.OK)]
	[InlineData(System.Windows.MessageBoxButton.YesNo, "Yes", System.Windows.MessageBoxResult.Yes)]
	[InlineData(System.Windows.MessageBoxButton.YesNoCancel, "Yes", System.Windows.MessageBoxResult.Yes)]
	public void MessageBoxPrimaryButtonUsesStandardResult(
		System.Windows.MessageBoxButton style,
		string expectedText,
		System.Windows.MessageBoxResult expectedResult)
	{
		Core.UI.ViewModels.MessageBoxWindowViewModel viewModel = new()
		{
			Title = "Test",
			Message = "Test",
			Level = System.Windows.MessageBoxImage.Information,
			Style = style,
			Callback = _ => { },
		};

		Assert.Equal(expectedText, viewModel.PrimaryButtonText);
		viewModel.PrimaryCommand.Execute();
		Assert.Equal(expectedResult, viewModel.Result);
	}

	[Theory]
	[InlineData(System.Windows.MessageBoxButton.OK, true, System.Windows.MessageBoxResult.OK)]
	[InlineData(System.Windows.MessageBoxButton.OKCancel, true, System.Windows.MessageBoxResult.Cancel)]
	[InlineData(System.Windows.MessageBoxButton.YesNo, false, System.Windows.MessageBoxResult.None)]
	[InlineData(System.Windows.MessageBoxButton.YesNoCancel, true, System.Windows.MessageBoxResult.Cancel)]
	public void MessageBoxWindowCloseUsesStandardResult(
		System.Windows.MessageBoxButton style,
		bool expectedCanClose,
		System.Windows.MessageBoxResult expectedResult)
	{
		Core.UI.ViewModels.MessageBoxWindowViewModel viewModel = new()
		{
			Title = "Test",
			Message = "Test",
			Level = System.Windows.MessageBoxImage.Information,
			Style = style,
			Callback = _ => { },
		};

		Assert.Equal(expectedCanClose, viewModel.TryCloseFromWindow());
		Assert.Equal(expectedResult, viewModel.Result);
	}

	[Fact]
	public void HierarchyRootAddSelectsNewEntityNodeInInspector()
	{
		using TestWorkspace workspace = TestWorkspace.Create();
		using EditorApp editor = EditorApp.Launch(workspace.RootPath);

		AutomationElement hierarchyTree = FindByAutomationId(editor.MainWindow, "NoxStudio.Hierarchy.Tree");
		Assert.Null(hierarchyTree.FindFirstDescendant(cf => cf.ByName("Main Scene")));
		Assert.NotNull(WaitForDescendantByName(hierarchyTree, "Main Camera"));

		CreateRootEntityFromHierarchyContextMenu(editor);

		AutomationElement titleText = WaitForDescendantByName(editor.MainWindow, "EntityNode 3");
		Assert.Equal(ControlType.Text, titleText.ControlType);

		InvokeTopMenuItem(editor, "File", "NoxStudio.File.SaveScene");
		string scenePath = workspace.GetAssetPath("Main Scene.noxscene");
		string sceneJson = ReadJsonFileWhenReady(scenePath, "Expected scene file to be saved");
		Assert.Contains("\"Name\": \"Main Scene\"", sceneJson, StringComparison.Ordinal);
		Assert.Contains("\"Name\": \"Main Camera\"", sceneJson, StringComparison.Ordinal);
		Assert.Contains("\"Name\": \"EntityNode 3\"", sceneJson, StringComparison.Ordinal);
	}

	[Fact]
	public void AssetBrowserSearchFindsAssetsUnderAssetsFolder()
	{
		using TestWorkspace workspace = TestWorkspace.Create();
		workspace.WriteAsset("Textures\\FlaUITexture.txt", "texture placeholder");
		workspace.WriteProjectFileOutsideAssets("OutsideAsset.txt", "must not be shown in Asset Browser");

		using EditorApp editor = EditorApp.Launch(workspace.RootPath);

		FindByAutomationId(editor.MainWindow, "NoxStudio.AssetBrowser.SearchBox").AsTextBox().Text = "FlaUITexture";

		Assert.NotNull(WaitForDescendantByName(editor.MainWindow, "FlaUITexture.txt"));
		Assert.Null(editor.MainWindow.FindFirstDescendant(cf => cf.ByName("OutsideAsset.txt")));
	}

	[Fact]
	public void ProjectSettingsOpensFromProjectMenu()
	{
		using TestWorkspace workspace = TestWorkspace.Create();
		using EditorApp editor = EditorApp.Launch(workspace.RootPath);

		WaitForDescendantByName(editor.MainWindow, "Project").Click();

		RetryResult<AutomationElement?> menuItemResult = WaitWhileNull(
			() => editor.Automation.GetDesktop().FindFirstDescendant(cf => cf.ByName("Project Settings")),
			UiTimeout);
		AutomationElement menuItem = menuItemResult.Result ?? throw new InvalidOperationException(
			$"Project Settings menu item was not shown.{DescribeLastException(menuItemResult)}");
		menuItem.Click();

		Assert.NotNull(FindByAutomationId(editor.MainWindow, "NoxStudio.ProjectSettingsView"));
		Assert.NotNull(FindByAutomationId(editor.MainWindow, "NoxStudio.ProjectSettings.SaveButton"));
		Assert.NotNull(FindByAutomationId(editor.MainWindow, "NoxStudio.ProjectSettings.PropertyInspector"));
		Assert.NotNull(FindByAutomationId(editor.MainWindow, "NoxStudio.PropertyInspector.TextField"));
	}

	[Fact]
	public void AvalonDockPaneActivationChangesHeaderColor()
	{
		using TestWorkspace workspace = TestWorkspace.Create();
		using EditorApp editor = EditorApp.Launch(workspace.RootPath);

		AutomationElement hierarchyView = FindByAutomationId(editor.MainWindow, "NoxStudio.HierarchyView");
		AutomationElement inspectorView = FindByAutomationId(editor.MainWindow, "NoxStudio.InspectorView");

		Color hierarchyInactiveColor = CaptureAverageColor(editor.MainWindow, GetHeaderSampleRectangle(hierarchyView));
		inspectorView.Click();
		Thread.Sleep(300);
		Color inspectorActiveColor = CaptureAverageColor(editor.MainWindow, GetHeaderSampleRectangle(inspectorView));

		hierarchyView.Click();
		Thread.Sleep(300);
		Color hierarchyActiveColor = CaptureAverageColor(editor.MainWindow, GetHeaderSampleRectangle(hierarchyView));

		Assert.True(ColorDistance(hierarchyInactiveColor, hierarchyActiveColor) >= 20,
			$"Hierarchy header color did not change enough. Inactive={hierarchyInactiveColor}, Active={hierarchyActiveColor}, InspectorActive={inspectorActiveColor}");
		Assert.True(ColorDistance(inspectorActiveColor, hierarchyActiveColor) < 90,
			$"Active pane colors are not similar. InspectorActive={inspectorActiveColor}, HierarchyActive={hierarchyActiveColor}");
	}

	/// <summary>
	/// テーマを順に切り替えても主要パネルが残ることと、テーマごとのスクリーンショットが保存されることを確かめる。
	/// </summary>
	/// <remarks>
	/// スクリーンショットは Editor 側 (NOX_STUDIO_SCREENSHOT_DIR) がビジュアルツリーから描いて保存する。
	/// CI は NOX_UI_SCREENSHOT_DIR で置き場を指定し、アーティファクトに上げて PR の見た目確認に使う。
	/// 指定が無い手元の実行では作業用フォルダーに出し、保存の経路自体は常に確かめる。
	/// </remarks>
	[Fact]
	public void ThemeMenuSwitchesAllThemesWithoutBreakingMainPanels()
	{
		using TestWorkspace workspace = TestWorkspace.Create();
		string screenshotDirectory = Environment.GetEnvironmentVariable("NOX_UI_SCREENSHOT_DIR") is { Length: > 0 } configured
			? configured
			: Path.Combine(workspace.RootPath, "screenshots");
		DeleteScreenshots(screenshotDirectory);

		using EditorApp editor = EditorApp.Launch(workspace.RootPath, new Dictionary<string, string>
		{
			["NOX_STUDIO_SCREENSHOT_DIR"] = screenshotDirectory,
		});
		// 起動の待ち時間は録らず、メインウィンドウが出てから録り始める。editor より後に宣言して先に止める
		using ScreenRecorder recorder = ScreenRecorder.StartIfRequested();

		foreach ((string themeKey, string themeName) in new[] { ("Gunmetal", "Gunmetal"), ("BrushedSteel", "Brushed Steel"), ("Bronze", "Bronze"), ("Monochrome", "Monochrome"), ("Nox", "Nox") })
		{
			InvokeThemeMenuItem(editor, themeKey);

			Assert.False(editor.HasExited, $"Editor exited after applying theme '{themeName}'.");
			Assert.NotNull(FindByAutomationId(editor.MainWindow, "NoxStudio.Hierarchy.Tree"));
			Assert.NotNull(FindByAutomationId(editor.MainWindow, "NoxStudio.Inspector.ComponentTree"));
			Assert.NotNull(FindByAutomationId(editor.MainWindow, "NoxStudio.Trace.List"));

			// 起動時のテーマへ戻す最後の 1 回は変更通知が出ないが、起動直後の保存で同じ名前のファイルが出来ている
			string screenshotPath = Path.Combine(screenshotDirectory, themeKey + ".png");
			WaitUntil(() => File.Exists(screenshotPath) && new FileInfo(screenshotPath).Length > 0,
				$"Screenshot for theme '{themeName}' was not written to {screenshotPath}.");

			// 録画を見る人が切り替わった結果を目で追えるよう、テーマごとに少し止める
			if (recorder.IsRecording)
			{
				Thread.Sleep(800);
			}
		}
	}

	/// <summary>
	/// デスクトップを ffmpeg で MP4 に録画する。PR の見た目確認用で、テストの合否には使わない。
	/// </summary>
	/// <remarks>
	/// 環境変数 NOX_UI_VIDEO_PATH に出力先があり、ffmpeg が PATH にあるときだけ録る。どちらかが欠けたら何もしない。
	/// 止めるときは標準入力へ q を送り、ffmpeg 自身に MP4 を閉じさせる (強制終了すると moov が書かれず再生できない)。
	/// 出力は読まない。標準出力・標準エラーをリダイレクトして読まないと、バッファが詰まって ffmpeg が止まるため。
	/// </remarks>
	private sealed class ScreenRecorder : IDisposable
	{
		/// <summary>録画の上限。テストが止まっても動画が際限なく伸びないようにする。</summary>
		private const int MaxSeconds = 120;

		private readonly Process? _Process;

		private ScreenRecorder(Process? process)
		{
			_Process = process;
		}

		public bool IsRecording => _Process != null;

		public static ScreenRecorder StartIfRequested()
		{
			string? outputPath = Environment.GetEnvironmentVariable("NOX_UI_VIDEO_PATH");
			if (string.IsNullOrWhiteSpace(outputPath))
			{
				return new ScreenRecorder(null);
			}

			Directory.CreateDirectory(Path.GetDirectoryName(outputPath)!);
			ProcessStartInfo startInfo = new()
			{
				FileName = "ffmpeg",
				UseShellExecute = false,
				RedirectStandardInput = true,
				CreateNoWindow = true,
			};
			foreach (string argument in new[]
			{
				"-hide_banner", "-loglevel", "error", "-y",
				"-f", "gdigrab", "-framerate", "12", "-draw_mouse", "1", "-i", "desktop",
				"-t", MaxSeconds.ToString(System.Globalization.CultureInfo.InvariantCulture),
				// libx264 の yuv420p は幅と高さが偶数でないと通らない
				"-vf", "scale=trunc(iw/2)*2:trunc(ih/2)*2",
				"-c:v", "libx264", "-preset", "veryfast", "-crf", "30", "-pix_fmt", "yuv420p",
				"-movflags", "+faststart",
				outputPath,
			})
			{
				startInfo.ArgumentList.Add(argument);
			}

			try
			{
				Process? process = Process.Start(startInfo);
				// gdigrab が最初のフレームを取り始めるまで待つ
				Thread.Sleep(1000);
				return new ScreenRecorder(process);
			}
			catch (System.ComponentModel.Win32Exception)
			{
				// ffmpeg が無い。録画は補助なので、テストは続ける
				return new ScreenRecorder(null);
			}
		}

		public void Dispose()
		{
			if (_Process == null)
			{
				return;
			}

			try
			{
				if (_Process.HasExited == false)
				{
					_Process.StandardInput.Write('q');
					_Process.StandardInput.Flush();
					if (_Process.WaitForExit(15000) == false)
					{
						_Process.Kill();
					}
				}
			}
			catch (InvalidOperationException)
			{
				// 既に終了している
			}
			catch (IOException)
			{
				// 標準入力が閉じている (ffmpeg が先に終了した)
			}
			finally
			{
				_Process.Dispose();
			}
		}
	}

	private static void DeleteScreenshots(string directory)
	{
		if (Directory.Exists(directory) == false)
		{
			return;
		}

		foreach (string file in Directory.EnumerateFiles(directory, "*.png"))
		{
			File.Delete(file);
		}
	}

	private static void WaitUntil(Func<bool> condition, string failureMessage)
	{
		Stopwatch stopwatch = Stopwatch.StartNew();
		while (condition() == false)
		{
			if (stopwatch.Elapsed > UiTimeout)
			{
				Assert.Fail(failureMessage);
			}
			Thread.Sleep(100);
		}
	}

	[Fact]
	public void RuntimeObjectDirtyFlagsTrackStringAndBooleanEdits()
	{
		FakeInspectorRuntimeObject runtimeObject = new();

		Assert.False(runtimeObject.IsDirty("Enabled"));
		Assert.False(runtimeObject.IsDirty("Title"));

		runtimeObject.SetValue("Enabled", true);
		runtimeObject.SetValue("Title", "Player");

		Assert.True(runtimeObject.IsDirty("Enabled"));
		Assert.True(runtimeObject.IsDirty("Title"));

		runtimeObject.ClearDirtyFlags();

		Assert.False(runtimeObject.IsDirty("Enabled"));
		Assert.False(runtimeObject.IsDirty("Title"));
	}

	/// <summary>
	/// 診断ビューの自動更新 (Runtime へ 1 秒ごとに Query を送るタイマー) が、
	/// AutoRefresh が有効で、View が見えていて、破棄されていない間だけ動くことを確かめる。
	/// </summary>
	/// <remarks>
	/// 閉じたドキュメントや裏に回ったタブで送り続けないための約束。View が見えた瞬間の取得 (Refresh) は
	/// Runtime のセッションを読むので、ここでは AutoRefresh を切ってから見せて通らないようにする。
	/// </remarks>
	[Fact]
	public void DiagnosticsAutoRefreshRunsOnlyWhileViewIsVisible()
	{
		using (Core.UI.ViewModels.MemoryProfilerViewModel memoryProfiler = new())
		{
			AssertRefreshTimerFollowsView(memoryProfiler, value => memoryProfiler.AutoRefresh = value);
		}

		using (Core.UI.ViewModels.RemoteInstanceManagerViewModel remoteInstances = new())
		{
			AssertRefreshTimerFollowsView(remoteInstances, value => remoteInstances.AutoRefresh = value);
		}
	}

	private static void AssertRefreshTimerFollowsView<TViewModel>(TViewModel viewModel, Action<bool> setAutoRefresh)
		where TViewModel : NoxUI.ViewModelBase, NoxUI.IViewVisibilityAware
	{
		FieldInfo timerField = typeof(TViewModel).GetField("_RefreshTimer", BindingFlags.NonPublic | BindingFlags.Instance)
			?? throw new InvalidOperationException($"{typeof(TViewModel).FullName} に _RefreshTimer が無い。テストを実装に合わせること。");
		System.Windows.Threading.DispatcherTimer timer = (System.Windows.Threading.DispatcherTimer)timerField.GetValue(viewModel)!;

		// 作っただけでは送らない (View が見えるまで待つ)
		Assert.False(timer.IsEnabled);

		setAutoRefresh(false);
		viewModel.OnViewVisibilityChanged(true);
		Assert.False(timer.IsEnabled);

		setAutoRefresh(true);
		Assert.True(timer.IsEnabled);

		// 裏に回った・閉じた
		viewModel.OnViewVisibilityChanged(false);
		Assert.False(timer.IsEnabled);

		setAutoRefresh(false);
		viewModel.OnViewVisibilityChanged(true);
		setAutoRefresh(true);
		Assert.True(timer.IsEnabled);

		// 破棄した後は、見え直しても自動更新を入れ直しても動かない
		viewModel.Dispose();
		Assert.False(timer.IsEnabled);
		viewModel.OnViewVisibilityChanged(false);
		viewModel.OnViewVisibilityChanged(true);
		setAutoRefresh(false);
		setAutoRefresh(true);
		Assert.False(timer.IsEnabled);
	}

	/// <summary>
	/// Editor と runtime.exe が TCP で繋がり、往復が成立することを確かめる。
	/// </summary>
	/// <remarks>
	/// RuntimeView の IsAttached は、GetMainSceneView の応答で受け取ったウィンドウハンドルを
	/// RuntimeView に取り込めたときだけ True になる。つまり True であること自体が
	/// 「Editor が問い合わせを送り、runtime が処理して応答し、Editor がそれを受け取った」
	/// ことの証拠になる。念のため送信数と受信数でも確かめる。
	///
	/// かつてはこの後にエンティティを作って同期を確かめていたが、runtime 側は
	/// EntityNode から ECS へ置き換わっており、Editor の Hierarchy と ECS の同期は
	/// まだ無い。その部分は同期を実装したときに、その仕様で書き直すこと。
	/// </remarks>
	[Fact]
	public void RebootButtonLaunchesRuntimeAndHostsWindowInRuntimeView()
	{
		string repositoryRoot = EditorApp.ResolveRepositoryRoot();
		string runtimeExecutablePath = ResolveRuntimeExecutablePath(repositoryRoot);
		Assert.True(File.Exists(runtimeExecutablePath), $"runtime.exe was not found. Build runtime before running this FlaUI test: {runtimeExecutablePath}");

		try
		{
			using EditorApp editor = EditorApp.Launch(repositoryRoot);

			FindByAutomationId(editor.MainWindow, "NoxStudio.RuntimeControl.RebootButton").AsButton().Invoke();

			WaitForAttachStatus(editor, "True", runtimeExecutablePath);
			WaitForDebugCounterAtLeast(editor, "Sent", 1, runtimeExecutablePath);
			WaitForDebugCounterAtLeast(editor, "Deserialized", 1, runtimeExecutablePath);
			Assert.False(editor.HasExited, "Studio exited after invoking the Reboot button.");
		}
		finally
		{
			KillRuntimeProcesses(runtimeExecutablePath);
		}
	}

	/// <summary>
	/// <paramref name="probe"/> が null 以外を返すまで待つ。UI Automation を使う待ちはすべてここを通す。
	/// </summary>
	/// <remarks>
	/// UI Automation の呼び出しは、Editor の UI スレッドが一時的に応答しないと
	/// TimeoutException (UIA_E_TIMEOUT) や COMException を投げる。FlaUI の Retry は既定では例外を握らないので、
	/// 1 回の例外で、待ち時間を使い切る前にテストが落ちる。実際に PR #34 の CI では、起動直後の
	/// GetMainWindow と FindFirstDescendant が 20 秒の待ちの途中 (13〜17 秒) で落ちた。
	/// ここでは例外も「まだ条件を満たしていない」として扱い、上限まで待つ。
	/// 満たせなかったときは <see cref="DescribeLastException{T}"/> で最後の例外を失敗メッセージに添える。
	/// </remarks>
	private static RetryResult<T?> WaitWhileNull<T>(Func<T?> probe, TimeSpan timeout)
		where T : class
	{
		return Retry.WhileNull(probe, timeout, ignoreException: true);
	}

	private static string DescribeLastException<T>(RetryResult<T> result)
	{
		Exception? exception = result.LastException;
		return exception == null
			? string.Empty
			: $" LastException={exception.GetType().Name}: {exception.Message}";
	}

	/// <summary>
	/// Editor が書き出した JSON ファイルを、完全な JSON として読めるようになるまで待って読む。
	/// </summary>
	/// <remarks>
	/// シーンの保存は File.Create (共有なし) で開いたまま書くので、存在を確かめた直後に読むと
	/// 「別のプロセスが使用中」の IOException になる。master の CI run #125 はこれで落ちた。
	/// .meta は File.WriteAllText (読み取り共有あり) で書くので、書きかけを読むこともありうる。
	/// どちらも、読めて JSON として解釈できるまで待てば、書き終わった内容だけを見られる。
	/// </remarks>
	private static string ReadJsonFileWhenReady(string path, string failureMessage)
	{
		RetryResult<string?> result = WaitWhileNull(
			() =>
			{
				string text = File.ReadAllText(path);
				using JsonDocument document = JsonDocument.Parse(text);
				return text;
			},
			UiTimeout);
		return result.Result ?? throw new InvalidOperationException(
			$"{failureMessage}: {path}.{DescribeLastException(result)}");
	}

	private static AutomationElement FindByAutomationId(AutomationElement root, string automationId)
	{
		RetryResult<AutomationElement?> result = WaitWhileNull(
			() => root.FindFirstDescendant(cf => cf.ByAutomationId(automationId)),
			UiTimeout);
		return result.Result ?? throw new InvalidOperationException(
			$"Element not found. AutomationId={automationId}{DescribeLastException(result)}");
	}

	private static AutomationElement WaitForDescendantByName(AutomationElement root, string name)
	{
		RetryResult<AutomationElement?> result = WaitWhileNull(
			() => root.FindFirstDescendant(cf => cf.ByName(name)),
			UiTimeout);
		return result.Result ?? throw new InvalidOperationException(
			$"Element not found. Name={name}{DescribeLastException(result)}");
	}

	private static void CreateRootEntityFromHierarchyContextMenu(EditorApp editor)
	{
		AutomationElement hierarchyTree = FindByAutomationId(editor.MainWindow, "NoxStudio.Hierarchy.Tree");
		RetryResult<AutomationElement?> result = WaitWhileNull(
			() =>
			{
				hierarchyTree.RightClick();
				return editor.Automation.GetDesktop().FindFirstDescendant(
					cf => cf.ByAutomationId("NoxStudio.Hierarchy.Context.CreateEntity"));
			},
			UiTimeout);
		AutomationElement createEntity = result.Result ?? throw new InvalidOperationException(
			$"Hierarchy context-menu item was not shown.{DescribeLastException(result)}");
		createEntity.Click();
	}

	private static void InvokeTopMenuItem(EditorApp editor, string topLevelName, string menuItemAutomationId)
	{
		WaitForDescendantByName(editor.MainWindow, topLevelName).Click();
		FindDesktopByAutomationId(editor, menuItemAutomationId).Click();
	}

	private static void InvokeThemeMenuItem(EditorApp editor, string themeKey)
	{
		editor.MainWindow.Click();
		Thread.Sleep(100);
		WaitForDescendantByName(editor.MainWindow, "View").AsMenuItem().Expand();
		WaitForDesktopElementByName(editor, "Theme").AsMenuItem().Expand();
		FindDesktopByAutomationId(editor, $"NoxStudio.Theme.{themeKey}").Click();
		Thread.Sleep(100);
	}

	private static AutomationElement WaitForDesktopElementByName(EditorApp editor, string name)
	{
		RetryResult<AutomationElement?> result = WaitWhileNull(
			() => editor.Automation.GetDesktop().FindFirstDescendant(cf => cf.ByName(name)),
			UiTimeout);
		return result.Result ?? throw new InvalidOperationException(
			$"Desktop element not found. Name={name}{DescribeLastException(result)}");
	}

	private static AutomationElement FindDesktopByAutomationId(EditorApp editor, string automationId)
	{
		RetryResult<AutomationElement?> result = WaitWhileNull(
			() => editor.Automation.GetDesktop().FindFirstDescendant(cf => cf.ByAutomationId(automationId)),
			UiTimeout);
		return result.Result ?? throw new InvalidOperationException(
			$"Desktop element not found. AutomationId={automationId}{DescribeLastException(result)}");
	}

	private static AutomationElement WaitForAttachStatus(EditorApp editor, string expectedText, string runtimeExecutablePath)
	{
		RetryResult<AutomationElement?> result = WaitWhileNull(
			() =>
			{
				AutomationElement root = editor.MainWindow;
				AutomationElement? status = root.FindFirstDescendant(cf => cf.ByAutomationId("NoxStudio.RuntimeView.AttachStatus"));
				return status?.Name.Contains(expectedText, StringComparison.Ordinal) == true ? status : null;
			},
			UiTimeout);

		return result.Result ?? throw new InvalidOperationException(
			$"Runtime view was not attached. Expected status text '{expectedText}'. EditorExited={editor.HasExited}. {GetRuntimeViewDiagnostics(editor.MainWindow)} {GetRuntimeDiagnostics(runtimeExecutablePath)}{DescribeLastException(result)}");
	}

	/// <summary>
	/// Editor が起動する runtime.exe のパス。Editor 側 (Core.RuntimeSession) と
	/// 同じ規則で解決しないと、テストが存在を確かめた exe と Editor が実際に
	/// 起動する exe がずれる。構成の決め方は Core.RuntimeConfiguration に一本化してある。
	/// </summary>
	private static string ResolveRuntimeExecutablePath(string repositoryRoot)
	{
		string configuration = Core.RuntimeConfiguration.ResolveDefault().ToString();
		return Path.Combine(repositoryRoot, "runtime", "build", "runtime", "x64", configuration, "runtime.exe");
	}

	private static void WaitForDebugCounterAtLeast(EditorApp editor, string counterName, int expectedMinimum, string runtimeExecutablePath)
	{
		RetryResult<AutomationElement?> result = WaitWhileNull(
			() =>
			{
				AutomationElement status = FindByAutomationId(editor.MainWindow, "NoxStudio.RuntimeView.AttachStatus");
				return GetDebugCounter(status.HelpText, counterName) >= expectedMinimum ? status : null;
			},
			UiTimeout);

		Assert.False(editor.HasExited, $"Editor exited while waiting for RuntimeView debug counter {counterName}>={expectedMinimum}. {GetRuntimeViewDiagnostics(editor.MainWindow)} {GetRuntimeDiagnostics(runtimeExecutablePath)}");
		Assert.True(result.Result != null, $"RuntimeView debug counter {counterName} did not reach {expectedMinimum}. {GetRuntimeViewDiagnostics(editor.MainWindow)} {GetRuntimeDiagnostics(runtimeExecutablePath)}{DescribeLastException(result)}");
	}

	private static int GetDebugCounter(string? debugText, string counterName)
	{
		if (string.IsNullOrWhiteSpace(debugText))
		{
			return 0;
		}

		string prefix = counterName + "=";
		foreach (string part in debugText.Split(';', StringSplitOptions.TrimEntries))
		{
			if (part.StartsWith(prefix, StringComparison.Ordinal) &&
				int.TryParse(part.AsSpan(prefix.Length), out int value))
			{
				return value;
			}
		}

		return 0;
	}

	private static Rectangle GetHeaderSampleRectangle(AutomationElement view)
	{
        Rectangle bounds = view.BoundingRectangle;
		return new Rectangle(
           bounds.Left + 8,
			Math.Max(0, bounds.Top - 19),
			Math.Max(1, Math.Min(120, bounds.Width - 16)),
			14);
	}

	private static Color CaptureAverageColor(Window mainWindow, Rectangle sampleRectangle)
	{
		mainWindow.Focus();
		using Bitmap bitmap = new(sampleRectangle.Width, sampleRectangle.Height);
		using Graphics graphics = Graphics.FromImage(bitmap);
		graphics.CopyFromScreen(sampleRectangle.Location, Point.Empty, sampleRectangle.Size);

		long r = 0;
		long g = 0;
		long b = 0;
		int count = 0;

		for (int y = 0; y < bitmap.Height; y++)
		{
			for (int x = 0; x < bitmap.Width; x++)
			{
				Color color = bitmap.GetPixel(x, y);
				r += color.R;
				g += color.G;
				b += color.B;
				count++;
			}
		}

		return Color.FromArgb((int)(r / count), (int)(g / count), (int)(b / count));
	}

	private static double ColorDistance(Color left, Color right)
	{
		int r = left.R - right.R;
		int g = left.G - right.G;
		int b = left.B - right.B;
		return Math.Sqrt((r * r) + (g * g) + (b * b));
	}

	private static string GetRuntimeViewDiagnostics(AutomationElement root)
	{
		AutomationElement? statusElement = root.FindFirstDescendant(cf => cf.ByAutomationId("NoxStudio.RuntimeView.AttachStatus"));
		string attachStatus = statusElement?.Name ?? "<missing>";
		string debugStatus = statusElement?.HelpText ?? "<missing>";

		return $"RuntimeView AttachStatus='{attachStatus}', DebugStatus='{debugStatus}'.";
	}

	private static string GetRuntimeDiagnostics(string runtimeExecutablePath)
	{
		List<string> diagnostics = new();
		foreach (Process process in Process.GetProcessesByName("runtime"))
		{
			try
			{
				string? path = null;
				try
				{
					path = process.MainModule?.FileName;
				}
				catch (InvalidOperationException)
				{
				}
				catch (System.ComponentModel.Win32Exception)
				{
				}
				catch (NotSupportedException)
				{
				}

				if (path == null || string.Equals(path, runtimeExecutablePath, StringComparison.OrdinalIgnoreCase))
				{
					diagnostics.Add($"PID={process.Id}, Exited={process.HasExited}, MainWindowHandle=0x{process.MainWindowHandle.ToInt64():X}, Title='{process.MainWindowTitle}', Windows={GetProcessWindowDiagnostics(process)}");
				}
			}
			finally
			{
				process.Dispose();
			}
		}

		return diagnostics.Count == 0 ? "No matching runtime.exe process was found." : string.Join("; ", diagnostics);
	}

	/// <summary>
	/// 起動に失敗した Editor のプロセスの様子 (メインウィンドウ、応答の有無、トップレベルのウィンドウ) を返す。
	/// </summary>
	private static string GetEditorProcessDiagnostics(int processId)
	{
		try
		{
			using Process process = Process.GetProcessById(processId);
			return $"PID={process.Id}, MainWindowHandle=0x{process.MainWindowHandle.ToInt64():X}, Title='{process.MainWindowTitle}', Responding={process.Responding}, Threads={process.Threads.Count}, Windows={GetProcessWindowDiagnostics(process)}";
		}
		catch (Exception ex)
		{
			return $"<editor process diagnostics failed: {ex.GetType().Name}: {ex.Message}>";
		}
	}

	private static string GetProcessWindowDiagnostics(Process process)
	{
		try
		{
			using UIA3Automation automation = new();
			Application application = Application.Attach(process);
			Window[] windows = application.GetAllTopLevelWindows(automation);
			return string.Join(" | ", windows.Select(window =>
				$"Window='{window.Name}' Children='{string.Join(", ", window.FindAllDescendants().Take(12).Select(child => child.Name).Where(name => string.IsNullOrWhiteSpace(name) == false))}'"));
		}
		catch (Exception ex)
		{
			return $"<window diagnostics failed: {ex.GetType().Name}: {ex.Message}>";
		}
	}

	private static void KillRuntimeProcesses(string runtimeExecutablePath)
	{
		foreach (Process process in Process.GetProcessesByName("runtime"))
		{
			try
			{
				string? path = null;
				try
				{
					path = process.MainModule?.FileName;
				}
				catch (InvalidOperationException)
				{
					continue;
				}
				catch (System.ComponentModel.Win32Exception)
				{
					continue;
				}
				catch (NotSupportedException)
				{
					continue;
				}

				if (string.Equals(path, runtimeExecutablePath, StringComparison.OrdinalIgnoreCase) && process.HasExited == false)
				{
					process.Kill(entireProcessTree: true);
					process.WaitForExit(5000);
				}
			}
			finally
			{
				process.Dispose();
			}
		}
	}

	private sealed class EditorApp : IDisposable
	{
		private readonly Application _Application;
		private readonly UIA3Automation _Automation;
		private bool _Disposed;

		public Window MainWindow { get; }
		public UIA3Automation Automation => _Automation;
		public bool HasExited => _Application.HasExited;

		private EditorApp(Application application, UIA3Automation automation, Window mainWindow)
		{
			_Application = application;
			_Automation = automation;
			MainWindow = mainWindow;
		}

		public static EditorApp Launch(string workspacePath, IReadOnlyDictionary<string, string>? environment = null)
		{
			string editorExecutablePath = ResolveEditorExecutablePath();
			ProcessStartInfo startInfo = new()
			{
				FileName = editorExecutablePath,
				Arguments = $"--EngineRootDir=\"{workspacePath}\"",
				WorkingDirectory = Path.GetDirectoryName(editorExecutablePath)!,
				UseShellExecute = false,
			};
			if (environment != null)
			{
				foreach ((string key, string value) in environment)
				{
					startInfo.Environment[key] = value;
				}
			}

			Application application = Application.Launch(startInfo);
			UIA3Automation automation = new();
			RetryResult<Window?> mainWindowResult = WaitWhileNull(
				() => application.GetMainWindow(automation, MainWindowProbeTimeout),
				LaunchTimeout);
			Window? mainWindow = mainWindowResult.Result;
			if (mainWindow == null)
			{
				// 起動に失敗した Editor を残すと、後のテストがデスクトップ全体を名前で探したときに
				// そのウィンドウを拾って巻き添えで落ちる。ここで片付けてから失敗させる。
				// Application.Kill は終了済みなら何もせず、中で起きた例外も握りつぶす (FlaUI 5.0.0)。
				// HasExited は投げうる (HasEditorExited を参照) ので、どちらも try に入れ、automation は finally で必ず破棄する。
				bool editorExited;
				string processDiagnostics = string.Empty;
				try
				{
					editorExited = HasEditorExited(application);
					// 生きているのにメインウィンドウが見つからないときは、何で止まっているか
					// (モーダルのダイアログ、応答なし など) を Kill する前に拾っておく
					if (editorExited == false)
					{
						processDiagnostics = " " + GetEditorProcessDiagnostics(application.ProcessId);
					}
					application.Kill();
				}
				finally
				{
					automation.Dispose();
				}

				throw new InvalidOperationException(
					$"Nox Studio main window was not created within {LaunchTimeout.TotalSeconds} seconds. EditorExited={editorExited}.{processDiagnostics}{DescribeLastException(mainWindowResult)}");
			}

			return new EditorApp(application, automation, mainWindow);
		}

		/// <summary>
		/// Editor が終了したかを返す。
		/// </summary>
		/// <remarks>
		/// FlaUI 5.0.0 の GetMainWindow (WaitWhileMainHandleIsMissing) は、持っている Process を破棄してから
		/// 同じ ID で探し直す。Editor が終了していると探し直しに失敗し、破棄済みの Process が残るので、
		/// HasExited が InvalidOperationException を投げる。これは Editor が見つからない、つまり終了したときにだけ
		/// 起こるので、終了済みとして扱う。起動失敗でいちばん多い形なので、ここで投げると失敗の説明が失われる。
		/// </remarks>
		private static bool HasEditorExited(Application application)
		{
			try
			{
				return application.HasExited;
			}
			catch (InvalidOperationException)
			{
				return true;
			}
		}

		public void Dispose()
		{
			if (_Disposed)
			{
				return;
			}

			try
			{
				if (_Application.HasExited == false)
				{
					_Application.Close();
				}
			}
			finally
			{
				if (_Application.HasExited == false)
				{
					_Application.Kill();
				}

				_Automation.Dispose();
				_Disposed = true;
			}
		}

		private static string ResolveEditorExecutablePath()
		{
			string repositoryRoot = ResolveRepositoryRoot();
			string configuration = ResolveBuildConfiguration();
			string executablePath = Path.Combine(repositoryRoot, "Editor", "Studio.Wpf", "bin", configuration, "net10.0-windows", "Studio.Wpf.exe");
			if (File.Exists(executablePath))
			{
				return executablePath;
			}

			string debugExecutablePath = Path.Combine(repositoryRoot, "Editor", "Studio.Wpf", "bin", "Debug", "net10.0-windows", "Studio.Wpf.exe");
			if (File.Exists(debugExecutablePath))
			{
				return debugExecutablePath;
			}

			throw new FileNotFoundException("Studio.Wpf.exe was not found. Build Studio.Wpf before running UI tests.", executablePath);
		}

		public static string ResolveRepositoryRoot()
		{
			DirectoryInfo? directory = new(AppContext.BaseDirectory);
			while (directory != null)
			{
				if (File.Exists(Path.Combine(directory.FullName, "Editor", "Studio.Wpf", "Studio.Wpf.csproj")))
				{
					return directory.FullName;
				}

				directory = directory.Parent;
			}

			throw new DirectoryNotFoundException("Could not resolve repository root from test output directory.");
		}

		private static string ResolveBuildConfiguration()
		{
			DirectoryInfo outputDirectory = new(AppContext.BaseDirectory);
			return outputDirectory.Parent?.Name ?? "Debug";
		}
	}

	private sealed class TestWorkspace : IDisposable
	{
		public string RootPath { get; }
		private bool _Disposed;

		private TestWorkspace(string rootPath)
		{
			RootPath = rootPath;
			Directory.CreateDirectory(GetAssetPath());
		}

		public static TestWorkspace Create()
		{
			string rootPath = Path.Combine(Path.GetTempPath(), "NoxStudioFlaUITests", Guid.NewGuid().ToString("N"));
			return new TestWorkspace(rootPath);
		}

		public void WriteAsset(string relativePath, string content)
		{
			string path = GetAssetPath(relativePath);
			Directory.CreateDirectory(Path.GetDirectoryName(path)!);
			File.WriteAllText(path, content);
		}

		public void WriteProjectFileOutsideAssets(string relativePath, string content)
		{
			string path = Path.Combine(RootPath, relativePath);
			Directory.CreateDirectory(Path.GetDirectoryName(path)!);
			File.WriteAllText(path, content);
		}

		public string GetAssetPath(string relativePath = "")
		{
			return Path.Combine(RootPath, "Assets", relativePath);
		}

		public void Dispose()
		{
			if (_Disposed)
			{
				return;
			}

			try
			{
				if (Directory.Exists(RootPath))
				{
					Directory.Delete(RootPath, recursive: true);
				}
			}
			catch (IOException)
			{
			}
			catch (UnauthorizedAccessException)
			{
			}
			finally
			{
				_Disposed = true;
			}
		}
	}

	[Core.Attributes.RuntimeWrapper("nox::FakeInspectorRuntimeObject")]
	private sealed class FakeInspectorRuntimeObject : Core.RuntimeObject
	{
		static FakeInspectorRuntimeObject()
		{
			Type holderType = typeof(Core.RuntimeObject)
				.GetNestedType("RuntimeRecordDeclHolder`1", BindingFlags.NonPublic)!
				.MakeGenericType(typeof(FakeInspectorRuntimeObject));
			holderType.GetField("Value", BindingFlags.Public | BindingFlags.Static)!.SetValue(null, CreateRuntimeRecordDecl());
		}

		private static Core.RuntimeRecordDecl CreateRuntimeRecordDecl()
		{
			Core.RuntimeTypeInfo boolType = new()
			{
				TypeKind = Core.RuntimeTypeKind.Bool,
				Size = 1,
				Alignment = 1,
				Name = "bool",
				FullName = "bool",
				Namespace = string.Empty,
			};
			Core.RuntimeTypeInfo stringType = new()
			{
				TypeKind = Core.RuntimeTypeKind.Class,
				Size = 24,
				Alignment = 8,
				Name = "string",
				FullName = "System.String",
				Namespace = "System",
			};
			Core.RuntimeTypeInfo recordType = new()
			{
				TypeKind = Core.RuntimeTypeKind.Class,
				Size = 1,
				Alignment = 1,
				Name = nameof(FakeInspectorRuntimeObject),
				FullName = "nox::FakeInspectorRuntimeObject",
				Namespace = "nox",
			};
			DataMemberAttribute remoteAttribute = new();
			return new Core.RuntimeRecordDecl
			{
				Name = nameof(FakeInspectorRuntimeObject),
				FullName = "nox::FakeInspectorRuntimeObject",
				Namespace = "nox",
				AttributeList = [],
				RecordList = [],
				EnumList = [],
				FunctionList = [],
				IsNoxObject = true,
				TypeInfo = recordType,
				VariableList =
				[
					new Core.RuntimeVariableDecl
					{
						Name = "Enabled",
						FullName = "nox::FakeInspectorRuntimeObject::Enabled",
						Namespace = "nox",
						AttributeList = [remoteAttribute],
						TypeInfo = boolType,
						VariableAttributeFlags = Core.RuntimeVariableAttributeFlag.None,
						OffsetBits = 0,
						BitFieldWidth = 0,
					},
					new Core.RuntimeVariableDecl
					{
						Name = "Title",
						FullName = "nox::FakeInspectorRuntimeObject::Title",
						Namespace = "nox",
						AttributeList = [remoteAttribute],
						TypeInfo = stringType,
						VariableAttributeFlags = Core.RuntimeVariableAttributeFlag.None,
						OffsetBits = 8,
						BitFieldWidth = 0,
					},
				],
			};
		}
	}
}
