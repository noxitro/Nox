// Copyright (c) 2023-2026 noxitro
// SPDX-License-Identifier: MIT

namespace Core.UI.ViewModels;

	/// <summary>
	/// RuntimeWindowを表示するためのViewModel
	/// </summary>
	public class RuntimeViewModel : ToolViewModel, IDisposable
	{
		#region 非公開フィールド
		private readonly Core.RuntimeSession _runtimeSession;
		private readonly System.Windows.Threading.DispatcherTimer _statusUpdateTimer;
		private bool _disposed;
		#endregion

		#region 公開プロパティ
		public IntPtr MainWindowHandle
		{
			get => field;
			set => SetProperty(ref field, value);
		}

		public string DebugStatus
		{
			get => field;
			private set => SetProperty(ref field, value);
		} = string.Empty;

		#endregion

		public RuntimeViewModel()
		{
			Title = "Runtime";
			_runtimeSession = Core.StudioManager.Instance.Workspace.RuntimeSessions.GetActiveOrMainSession();
			_runtimeSession.ProcessChanged += OnRuntimeProcessChanged;
			_runtimeSession.MainSceneViewChanged += OnMainSceneViewChanged;
			_statusUpdateTimer = new System.Windows.Threading.DispatcherTimer
			{
				Interval = TimeSpan.FromMilliseconds(250),
			};
			_statusUpdateTimer.Tick += (_, _) => UpdateDebugStatus();
			_statusUpdateTimer.Start();
			UpdateMainView();
			UpdateDebugStatus();
		}

		private void OnRuntimeProcessChanged(object? sender, EventArgs e)
		{
			if (_disposed)
			{
				return;
			}

			UpdateMainView();
		}

		private void OnMainSceneViewChanged(object? sender, EventArgs e)
		{
			if (_disposed)
			{
				return;
			}

			UpdateMainView();
		}

		private void UpdateMainView()
		{
			System.Windows.Threading.Dispatcher? dispatcher = System.Windows.Application.Current?.Dispatcher;
			if (NoxUI.DispatcherHelper.IsShuttingDown(dispatcher))
			{
				return;
			}

			if (dispatcher!.CheckAccess() == false)
			{
				NoxUI.DispatcherHelper.TryBeginInvoke(dispatcher, UpdateMainView);
				return;
			}

			//MainView = _runtimeSession.MainSceneView;
			MainWindowHandle = _runtimeSession.MainSceneViewWindowHandle;
			UpdateDebugStatus();
		}

		private void UpdateDebugStatus()
		{
			if (_disposed)
			{
				return;
			}

			Core.Net.RuntimeRemoteClient remoteClient = _runtimeSession.RemoteClient;
			Core.Net.SocketScheduler socketScheduler = Core.StudioManager.Instance.GetEngineSystem<Core.Net.SocketScheduler>();
			string handle = MainWindowHandle == IntPtr.Zero ? "null" : $"0x{MainWindowHandle.ToInt64():X}";
			DebugStatus = $"State={remoteClient.State}; Attempts={remoteClient.ConnectionAttemptCount}; Sent={remoteClient.SentQueryCount}; Received={remoteClient.ReceivedByteCount}; Deserialized={remoteClient.DeserializedEntityCount}; ExecutedQueries={remoteClient.ExecutedQueryCount}; Buffered={remoteClient.BufferedByteCount}; Handle={handle}; Error={remoteClient.LastWorkerError}; ConnectError={remoteClient.LastConnectionError}; Scheduler={socketScheduler.UpdateCount}; Clients={socketScheduler.ClientCount}; PendingClients={socketScheduler.PendingClientRequestCount}; SchedulerError={socketScheduler.LastError}";
		}

		public override void Dispose()
		{
			if (_disposed)
			{
				return;
			}

			_runtimeSession.ProcessChanged -= OnRuntimeProcessChanged;
			_runtimeSession.MainSceneViewChanged -= OnMainSceneViewChanged;
			_statusUpdateTimer.Stop();
			_disposed = true;
		}
	}
