// Copyright (c) 2023-2026 noxitro
// SPDX-License-Identifier: MIT

using System.Diagnostics;
using Nox;

namespace Core;

	public enum RuntimeSessionKind : byte
	{
		Main,
		ModelPreview,
		PlayClient,
		DedicatedServer,
		Custom,
	}

	public sealed class RuntimeSession : IDisposable
	{
		#region 非公開フィールド
		private static int _nextId;
		private Process? _process;
		private EventHandler? _processChanged;
		private EventHandler? _mainSceneViewChanged;
		private Nox.DelegateHandle _handleRuntimeConnected = default;
		private readonly Core.Net.RuntimeRemoteClient _remoteClient;
		//private Core.RuntimeWrapper.SceneView? _MainSceneView;
		private IntPtr _mainSceneViewWindowHandle;
		private bool _isMainSceneViewQueryPending;
		private bool _disposed;
		#endregion

		#region 公開プロパティ
		public int Id { get; }
		public Workspace Workspace { get; }
		public RuntimeSessionKind Kind { get; }
		public PlatformType Platform { get; set; } = PlatformType.X64;
		public ConfigurationType ConfigurationType { get; set; } = RuntimeConfiguration.ResolveDefault();
		public string RuntimeExecutablePath => Path.GetFullPath(Path.Combine(
			Workspace.RuntimeRootPath,
			"build",
			"runtime",
			Platform.GetName().ToString(),
			ConfigurationType.GetName().ToString(),
			"runtime.exe"));
		public Process? Process => _process;
		public Core.Net.RuntimeRemoteClient RemoteClient => _remoteClient;
	//	public Core.RuntimeWrapper.SceneView? MainSceneView => _MainSceneView;
		public IntPtr MainSceneViewWindowHandle => _mainSceneViewWindowHandle;
		public event EventHandler? ProcessChanged
		{
			add => _processChanged += value;
			remove => _processChanged -= value;
		}
		public event EventHandler? MainSceneViewChanged
		{
			add => _mainSceneViewChanged += value;
			remove => _mainSceneViewChanged -= value;
		}
		#endregion

		public RuntimeSession(Workspace workspace, RuntimeSessionKind kind)
		{
			Workspace = workspace;
			Kind = kind;
			Id = Interlocked.Increment(ref _nextId);
			_remoteClient = new Core.Net.RuntimeRemoteClient(this);
		}

		public bool Reboot()
		{
			Nox.Util.Assert(_disposed == false, "RuntimeSession is disposed.");

			try
			{
				StopProcess();

				string runtimeExeFullPath = RuntimeExecutablePath;
				if (System.IO.File.Exists(runtimeExeFullPath) == false)
				{
					Nox.LogTrace.WarningLine<Core.LogId.Runtime>("Runtime.exe が見つかりません: {0}", runtimeExeFullPath);
					return false;
				}

				KillExistingRuntimeProcess(runtimeExeFullPath);

				ProcessStartInfo psi = new()
				{
					FileName = runtimeExeFullPath,
					Arguments = "--studio",//	studio モードで起動することで、Runtime側でスタジオからの接続待ち受けが有効になる
                WorkingDirectory = Path.GetDirectoryName(runtimeExeFullPath) ?? Environment.CurrentDirectory,
					UseShellExecute = true,
				};

				_process = System.Diagnostics.Process.Start(psi);
				Nox.Util.Assert(_process != null, "Runtime.exeの起動に失敗しました:{0}", runtimeExeFullPath);
				Process runtimeProcess = _process;

				if (Workspace.ProjectSettings.EditorCore().VSAttachWithStartup)
				{
					//Nox.VisualStudioAttach.AttachToProcess(_process.Id, runtimeExeFullPath);
				}

				try
				{
					runtimeProcess.WaitForInputIdle(5000);
				}
				catch (Exception ex) when (ex is InvalidOperationException || ex is System.ComponentModel.Win32Exception)
				{
					Nox.LogTrace.WarningLine<Core.LogId.Runtime>("Runtime.exeの入力待機に失敗しました: {0}", ex);
				}

				_processChanged?.Invoke(this, EventArgs.Empty);

				StartTcpConnection();
				return true;
			}
			catch (Exception ex)
			{
				Nox.LogTrace.ErrorLine<Core.LogId.Runtime>("Reboot Task Error: {0}", ex);
				throw;
			}
		}

		public void StartTcpConnection()
		{
			Nox.Util.Assert(_disposed == false, "RuntimeSession is disposed.");

			_handleRuntimeConnected.Dispose();
			_handleRuntimeConnected = RemoteClient.RegisterRuntimeConnectedEvent(RuntimeConnected);
			RemoteClient.Startup(new Net.Client.InitializeContext()
			{
				Hostname = "127.0.0.1",
				Port = 86
			});
		}

		public void Dispose()
		{
			if (_disposed)
			{
				return;
			}

			_handleRuntimeConnected.Dispose();
			StopProcess();
			((IDisposable)RemoteClient).Dispose();
			_disposed = true;
		}

		private void RuntimeConnected()
		{
			Workspace.SceneHierarchy.SyncRuntimeObjects();

			if (_mainSceneViewWindowHandle != IntPtr.Zero || _isMainSceneViewQueryPending)
			{
				return;
			}

			_isMainSceneViewQueryPending = true;
			RemoteClient.SendQuery(new Core.RuntimeRemote.GetMainSceneView(),
				(Core.RuntimeRemote.Response respose) =>
				{
					_isMainSceneViewQueryPending = false;
					RuntimeRemote.SceneViewInfo sceneViewInfo = Nox.Util.Cast<Core.RuntimeRemote.SceneViewInfo>(respose);
					IntPtr mainWindowHandle = (IntPtr)sceneViewInfo.MainWindowHandle;
					Nox.Util.Assert(mainWindowHandle != IntPtr.Zero, "SceneViewのウィンドウハンドル取得に失敗しました");
					SetMainSceneViewWindowHandle(mainWindowHandle);
				});
		}

		//private void SetMainSceneView(Core.RuntimeWrapper.SceneView? sceneView)
		//{
		//	_MainSceneView = sceneView;
		//	_mainSceneViewChanged?.Invoke(this, EventArgs.Empty);
		//}

		private void SetMainSceneViewWindowHandle(IntPtr windowHandle)
		{
			_mainSceneViewWindowHandle = windowHandle;
			if (windowHandle == IntPtr.Zero)
			{
				_isMainSceneViewQueryPending = false;
			}
			_mainSceneViewChanged?.Invoke(this, EventArgs.Empty);
		}

		private void StopProcess()
		{
			Process? process = _process;
			if (process == null)
			{
				return;
			}

			_process = null;
			TryKill(process);
			TryWaitForExit(process, 5000);

			process.Dispose();
			//SetMainSceneView(null);
			SetMainSceneViewWindowHandle(IntPtr.Zero);
			_processChanged?.Invoke(this, EventArgs.Empty);
		}

		private static void KillExistingRuntimeProcess(string runtimeExeFullPath)
		{
			foreach (Process p in Process.GetProcessesByName("runtime"))
			{
				try
				{
					string? path;
					try
					{
						path = p.MainModule?.FileName;
					}
					catch (Exception ex) when (ex is InvalidOperationException || ex is System.ComponentModel.Win32Exception || ex is NotSupportedException)
					{
						Nox.LogTrace.WarningLine<Core.LogId.Runtime>("既存 runtime.exe のパス取得に失敗しました: {0}", ex);
						path = null;
					}

					if (!string.IsNullOrEmpty(path) && string.Equals(path, runtimeExeFullPath, StringComparison.OrdinalIgnoreCase))
					{
						TryKill(p);
						TryWaitForExit(p, 2000);
					}
				}
				catch (Exception ex)
				{
					Nox.LogTrace.ErrorLine<Core.LogId.Runtime>("既存 runtime.exe の終了に失敗しました: {0}", ex);
				}
				finally
				{
					p.Dispose();
				}
			}
		}

		private static void TryKill(Process process)
		{
			try
			{
				process.Kill();
			}
			catch (Exception ex) when (ex is InvalidOperationException || ex is System.ComponentModel.Win32Exception || ex is NotSupportedException)
			{
				Nox.LogTrace.WarningLine<Core.LogId.Runtime>("runtime.exe の終了要求に失敗しました: {0}", ex);
			}
		}

		private static void TryWaitForExit(Process process, int milliseconds)
		{
			try
			{
				process.WaitForExit(milliseconds);
			}
			catch (Exception ex) when (ex is InvalidOperationException || ex is System.ComponentModel.Win32Exception || ex is NotSupportedException)
			{
				Nox.LogTrace.WarningLine<Core.LogId.Runtime>("runtime.exe の終了待機に失敗しました: {0}", ex);
			}
		}
	}
