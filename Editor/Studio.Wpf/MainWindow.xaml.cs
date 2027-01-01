// Copyright (c) 2023-2026 noxitro
// SPDX-License-Identifier: MIT

using System;
using System.Collections.Generic;
using System.ComponentModel;
using System.Linq;
using System.Windows;
using AvalonDock.Layout;
using Studio.Wpf.ViewModels;

namespace Studio.Wpf;

public partial class MainWindow : Window
{
    private LayoutDocument? _ProjectSettingsDocument;
    private LayoutDocument? _ThemeSettingsDocument;
    private LayoutDocument? _EngineSystemGraphDocument;
    private LayoutDocument? _RemoteInstanceManagerDocument;
    private LayoutDocument? _MemoryProfilerDocument;
    private bool _ShutdownPrepared;
    private readonly MainWindowViewModel _ViewModel;
    private readonly string? _ScreenshotDirectory = WindowScreenshot.ResolveDirectory();

    public MainWindow()
    {
        InitializeComponent();
        _ViewModel = new MainWindowViewModel();
        DataContext = _ViewModel;
        _ViewModel.Theme.PropertyChanged += OnThemePropertyChanged;
        ContentRendered += OnContentRendered;
        Core.UI.ProjectSettingsViewService.Register(ShowProjectSettings);
        ThemeSettingsViewService.Register(ShowThemeSettings);
        Core.UI.CoreDiagnosticsViewService.Register(ShowCoreDiagnosticsView);
        Closing += OnWindowClosing;
        Closed += OnClosed;
    }

    protected override void OnSourceInitialized(EventArgs e)
    {
        base.OnSourceInitialized(e);
        WindowCaptionTheme.Apply(this);
    }

    private void OnThemePropertyChanged(object? sender, PropertyChangedEventArgs e)
    {
        if (e.PropertyName == nameof(Studio.Wpf.Themes.IThemeService.CurrentThemeKey))
        {
            WindowCaptionTheme.Apply(this);
            CaptureScreenshotWhenIdle();
        }
    }

    private void OnContentRendered(object? sender, EventArgs e)
    {
        CaptureScreenshotWhenIdle();
    }

    /// <summary>
    /// 描画が落ち着いた後 (アイドル時) に、現在のテーマ名でスクリーンショットを保存する。
    /// CI の UI テスト用の口で、環境変数が無ければ何もしない。
    /// </summary>
    private void CaptureScreenshotWhenIdle()
    {
        if (_ScreenshotDirectory is not string directory)
        {
            return;
        }

        string themeKey = _ViewModel.Theme.CurrentThemeKey;
        Dispatcher.BeginInvoke(
            System.Windows.Threading.DispatcherPriority.ApplicationIdle,
            new Action(() => WindowScreenshot.Save(this, directory, themeKey)));
    }

    private void ShowProjectSettings()
    {
        if (_ProjectSettingsDocument == null || _ProjectSettingsDocument.Root == null)
        {
            ReleaseDocument(_ProjectSettingsDocument);
            Core.UI.Views.ProjectSettingsView view = new();
            _ProjectSettingsDocument = new LayoutDocument
            {
                Title = "Project Settings",
                ContentId = "ProjectSettings",
                CanClose = true,
                CanFloat = false,
                Content = view,
            };
            _ProjectSettingsDocument.Closing += OnProjectSettingsClosing;
            _ProjectSettingsDocument.Closed += OnOwnedDocumentClosed;
            MainDocumentPane.Children.Add(_ProjectSettingsDocument);
        }

        _ProjectSettingsDocument.IsSelected = true;
    }

    private void ShowThemeSettings()
    {
        if (_ThemeSettingsDocument == null || _ThemeSettingsDocument.Root == null)
        {
            ReleaseDocument(_ThemeSettingsDocument);
            Views.ThemeSettingsView view = new();
            _ThemeSettingsDocument = new LayoutDocument
            {
                Title = "Theme Settings",
                ContentId = "ThemeSettings",
                CanClose = true,
                CanFloat = false,
                Content = view,
            };
            _ThemeSettingsDocument.Closing += OnThemeSettingsClosing;
            _ThemeSettingsDocument.Closed += OnOwnedDocumentClosed;
            MainDocumentPane.Children.Add(_ThemeSettingsDocument);
        }

        _ThemeSettingsDocument.IsSelected = true;
    }

    private void ShowCoreDiagnosticsView(Core.UI.CoreDiagnosticsViewKind kind)
    {
        LayoutDocument document = kind switch
        {
            Core.UI.CoreDiagnosticsViewKind.EngineSystemGraph => GetOrCreateEngineSystemGraphDocument(),
            Core.UI.CoreDiagnosticsViewKind.RemoteInstances => GetOrCreateRemoteInstanceManagerDocument(),
            Core.UI.CoreDiagnosticsViewKind.MemoryProfiler => GetOrCreateMemoryProfilerDocument(),
            _ => throw new ArgumentOutOfRangeException(nameof(kind), kind, null),
        };
        document.IsSelected = true;
    }

    private LayoutDocument GetOrCreateEngineSystemGraphDocument()
    {
        if (_EngineSystemGraphDocument == null || _EngineSystemGraphDocument.Root == null)
        {
            ReleaseDocument(_EngineSystemGraphDocument);
            _EngineSystemGraphDocument = CreateDiagnosticsDocument("EngineSystem Graph", "EngineSystemGraph", new Core.UI.Views.EngineSystemGraphView());
        }
        return _EngineSystemGraphDocument;
    }

    private LayoutDocument GetOrCreateRemoteInstanceManagerDocument()
    {
        if (_RemoteInstanceManagerDocument == null || _RemoteInstanceManagerDocument.Root == null)
        {
            ReleaseDocument(_RemoteInstanceManagerDocument);
            _RemoteInstanceManagerDocument = CreateDiagnosticsDocument("Remote Instances", "RemoteInstances", new Core.UI.Views.RemoteInstanceManagerView());
        }
        return _RemoteInstanceManagerDocument;
    }

    private LayoutDocument GetOrCreateMemoryProfilerDocument()
    {
        if (_MemoryProfilerDocument == null || _MemoryProfilerDocument.Root == null)
        {
            ReleaseDocument(_MemoryProfilerDocument);
            _MemoryProfilerDocument = CreateDiagnosticsDocument("Memory Profiler", "MemoryProfiler", new Core.UI.Views.MemoryProfilerView());
        }
        return _MemoryProfilerDocument;
    }

    private LayoutDocument CreateDiagnosticsDocument(string title, string contentId, object content)
    {
        LayoutDocument document = new()
        {
            Title = title,
            ContentId = contentId,
            CanClose = true,
            CanFloat = false,
            Content = content,
        };
        document.Closed += OnOwnedDocumentClosed;
        MainDocumentPane.Children.Add(document);
        return document;
    }

    /// <summary>
    /// MainWindow が開いた閉じられるドキュメント (設定と診断ビュー) が閉じられたら、手放してフィールドを空ける。
    /// </summary>
    private void OnOwnedDocumentClosed(object? sender, System.EventArgs e)
    {
        if (sender is not LayoutDocument document)
        {
            return;
        }

        ReleaseDocument(document);
        ForgetDocument(ref _ProjectSettingsDocument, document);
        ForgetDocument(ref _ThemeSettingsDocument, document);
        ForgetDocument(ref _EngineSystemGraphDocument, document);
        ForgetDocument(ref _RemoteInstanceManagerDocument, document);
        ForgetDocument(ref _MemoryProfilerDocument, document);
    }

    private static void ForgetDocument(ref LayoutDocument? field, LayoutDocument document)
    {
        if (ReferenceEquals(field, document))
        {
            field = null;
        }
    }

    /// <summary>
    /// ドキュメントに付けたイベントを外し、View の ViewModel を破棄する。閉じたときのほか、
    /// Closed を経ずにレイアウトから外れていたもの (Root が null) を作り直す前にも呼ぶ。
    /// 診断ビューの ViewModel は Runtime へ 1 秒ごとに Query を送るタイマーを持つので、
    /// 閉じたときに破棄しないと送り続け、開き直すたびに送り手が増える。
    /// これらの ViewModel は DI に Transient で登録してあり、View ごとに別のインスタンスなので、ここで破棄してよい。
    /// </summary>
    private void ReleaseDocument(LayoutDocument? document)
    {
        if (document == null)
        {
            return;
        }

        document.Closing -= OnProjectSettingsClosing;
        document.Closing -= OnThemeSettingsClosing;
        document.Closed -= OnOwnedDocumentClosed;
        if (document.Content is FrameworkElement { DataContext: IDisposable disposable })
        {
            disposable.Dispose();
        }
    }

    private void OnProjectSettingsClosing(object? sender, CancelEventArgs e)
    {
        if (sender is not LayoutDocument { Content: Core.UI.Views.ProjectSettingsView view })
        {
            return;
        }

        if (view.DataContext is Core.UI.ViewModels.ProjectSettingsViewModel viewModel)
        {
            e.Cancel = viewModel.ConfirmClose() == false;
        }
    }

    private void OnThemeSettingsClosing(object? sender, CancelEventArgs e)
    {
        if (sender is not LayoutDocument { Content: Views.ThemeSettingsView view })
        {
            return;
        }

        if (view.DataContext is Studio.Wpf.ViewModels.ThemeSettingsViewModel viewModel)
        {
            e.Cancel = viewModel.ConfirmClose() == false;
        }
    }

    private void OnWindowClosing(object? sender, CancelEventArgs e)
    {
        e.Cancel = ConfirmProjectSettingsClose() == false || ConfirmThemeSettingsClose() == false;
    }

    private void OnClosed(object? sender, System.EventArgs e)
    {
        if (_ShutdownPrepared == false)
        {
            PrepareForShutdown();
        }
        _ViewModel.Theme.PropertyChanged -= OnThemePropertyChanged;
        Core.UI.ProjectSettingsViewService.Unregister(ShowProjectSettings);
        ThemeSettingsViewService.Unregister(ShowThemeSettings);
        Core.UI.CoreDiagnosticsViewService.Unregister(ShowCoreDiagnosticsView);
    }

    private void PrepareForShutdown()
    {
        if (_ShutdownPrepared)
        {
            return;
        }

        _ShutdownPrepared = true;
        Core.StudioManager.Instance.Workspace.RuntimeSessions.Dispose();
        DisposeOwnedDataContexts();
    }

    private void DisposeOwnedDataContexts()
    {
        HashSet<object> disposed = new(ReferenceEqualityComparer.Instance);
        TryDisposeDataContext(this, disposed);
        // 操作レールはドッキング領域の外にあるので、LayoutContent の走査では拾えない。状態読み取りのタイマーを止める
        TryDisposeDataContext(RuntimeControl, disposed);
        foreach (LayoutContent content in DockManager.Layout.Descendents().OfType<LayoutContent>())
        {
            TryDisposeDataContext(content.Content, disposed);
        }
        // 閉じたドキュメントは Closed で破棄済み。Closed を経ずにレイアウトから外れたものは上の走査で拾えないので、
        // 開いたまま持っているドキュメントも直接見る (レイアウトに残っていれば disposed で重複を避ける)
        TryDisposeDataContext(_ProjectSettingsDocument?.Content, disposed);
        TryDisposeDataContext(_ThemeSettingsDocument?.Content, disposed);
        TryDisposeDataContext(_EngineSystemGraphDocument?.Content, disposed);
        TryDisposeDataContext(_RemoteInstanceManagerDocument?.Content, disposed);
        TryDisposeDataContext(_MemoryProfilerDocument?.Content, disposed);
    }

    private static void TryDisposeDataContext(object? owner, HashSet<object> disposed)
    {
        if (owner is not FrameworkElement { DataContext: IDisposable disposable } element)
        {
            return;
        }

        if (element.DataContext != null && disposed.Add(element.DataContext))
        {
            disposable.Dispose();
        }
    }

    private bool ConfirmProjectSettingsClose()
    {
        if (_ProjectSettingsDocument?.Content is not Core.UI.Views.ProjectSettingsView view)
        {
            return true;
        }

        return view.DataContext is not Core.UI.ViewModels.ProjectSettingsViewModel viewModel || viewModel.ConfirmClose();
    }

    private bool ConfirmThemeSettingsClose()
    {
        if (_ThemeSettingsDocument?.Content is not Views.ThemeSettingsView view)
        {
            return true;
        }

        return view.DataContext is not Studio.Wpf.ViewModels.ThemeSettingsViewModel viewModel || viewModel.ConfirmClose();
    }
}
