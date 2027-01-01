// Copyright (c) 2023-2026 noxitro
// SPDX-License-Identifier: MIT

using System.Collections.ObjectModel;
using System.Globalization;
using System.Windows.Threading;

namespace Core.UI.ViewModels;

	public sealed class MemoryAllocationViewModel : NoxUI.ViewModelBase
	{
		public ushort ProfileHandle { get; init; }
		public uint Size { get; init; }
		public uint AlignSize { get; init; }
		public required string InstanceType { get; init; }
		public required string SegmentType { get; init; }
		public required string CallStack { get; init; }
	}

	public sealed class MemoryProfilerViewModel : NoxUI.ViewModelBase, IDisposable, NoxUI.IViewVisibilityAware
	{
		private readonly DispatcherTimer _refreshTimer;
		private readonly object _snapshotPendingLock = new();
		private bool _snapshotPending;
		private bool _viewVisible;
		private bool _disposed;

		public ObservableCollection<MemoryAllocationViewModel> Allocations { get; } = new();

		public string StatusText
		{
			get => field;
			private set => SetProperty(ref field, value);
		} = string.Empty;

		public string SummaryText
		{
			get => field;
			private set => SetProperty(ref field, value);
		} = string.Empty;

		public bool AutoRefresh
		{
			get => field;
			set
			{
				if (SetProperty(ref field, value))
				{
					UpdateRefreshTimer();
				}
			}
		} = true;

		public NoxUI.ViewModelCommand RefreshCommand => field ??= new(Refresh);

		public MemoryProfilerViewModel()
		{
			_refreshTimer = new DispatcherTimer
			{
				Interval = TimeSpan.FromMilliseconds(1000),
			};
			_refreshTimer.Tick += (_, _) => Refresh();
			// 最初の取得とタイマーの開始は、View が見えたとき (OnViewVisibilityChanged) に行う
		}

		/// <summary>
		/// View の表示状態を受け取る。自動更新は Runtime へ Query を送り続けるので、
		/// 閉じたドキュメントや裏に回ったタブでは止め、見えたらすぐ取り直してから再開する。
		/// </summary>
		public void OnViewVisibilityChanged(bool isVisible)
		{
			if (_viewVisible == isVisible)
			{
				return;
			}

			_viewVisible = isVisible;
			UpdateRefreshTimer();
			if (isVisible && AutoRefresh && _disposed == false)
			{
				Refresh();
			}
		}

		private void UpdateRefreshTimer()
		{
			_refreshTimer.IsEnabled = AutoRefresh && _viewVisible && _disposed == false;
		}

		private void Refresh()
		{
			if (BeginSnapshotRequest() == false)
			{
				return;
			}

			Core.RuntimeSession session = Core.StudioManager.Instance.Workspace.RuntimeSessions.GetActiveOrMainSession();
			if (session.RemoteClient.IsConnected == false)
			{
				EndSnapshotRequest();
				StatusText = "Runtime is not connected.";
				SummaryText = string.Empty;
				Allocations.Clear();
				return;
			}

			StatusText = "Requesting memory profiler snapshot...";
			session.RemoteClient.SendQuery(new Core.RuntimeRemote.GetMemoryProfilerSnapshotQuery(), response =>
			{
				EndSnapshotRequest();
				if (_disposed)
				{
					return;
				}

				Core.RuntimeRemote.MemoryProfilerSnapshotResponse snapshotResponse = Nox.Util.Cast<Core.RuntimeRemote.MemoryProfilerSnapshotResponse>(response);
				Dispatcher? dispatcher = System.Windows.Application.Current?.Dispatcher;
				void Apply() => ApplySnapshot(snapshotResponse.SnapshotText);

				if (NoxUI.DispatcherHelper.IsShuttingDown(dispatcher))
				{
					return;
				}

				if (dispatcher!.CheckAccess() == false)
				{
					NoxUI.DispatcherHelper.TryBeginInvoke(dispatcher, Apply);
				}
				else
				{
					Apply();
				}
			});
		}

		private bool BeginSnapshotRequest()
		{
			lock (_snapshotPendingLock)
			{
				if (_snapshotPending)
				{
					return false;
				}

				_snapshotPending = true;
				return true;
			}
		}

		private void EndSnapshotRequest()
		{
			lock (_snapshotPendingLock)
			{
				_snapshotPending = false;
			}
		}

		private void ApplySnapshot(string snapshotText)
		{
			Allocations.Clear();
			uint totalBytes = 0;
			uint allocationCount = 0;
			bool enabled = false;
			uint truncatedCount = 0;

			foreach (string line in snapshotText.Split('\n', StringSplitOptions.RemoveEmptyEntries | StringSplitOptions.TrimEntries))
			{
				string[] parts = line.Split('|');
				if (parts.Length == 0)
				{
					continue;
				}

				if (string.Equals(parts[0], "SUMMARY", StringComparison.Ordinal) && parts.Length >= 5)
				{
					enabled = parts[1] == "1";
					allocationCount = ParseUInt32(parts[2]);
					totalBytes = ParseUInt32(parts[3]);
					truncatedCount = ParseUInt32(parts[4]);
				}
				else if (string.Equals(parts[0], "ALLOC", StringComparison.Ordinal) && parts.Length >= 7)
				{
					Allocations.Add(new MemoryAllocationViewModel
					{
						ProfileHandle = (ushort)ParseUInt32(parts[1]),
						Size = ParseUInt32(parts[2]),
						AlignSize = ParseUInt32(parts[3]),
						InstanceType = parts[4],
						SegmentType = parts[5],
						CallStack = parts[6],
					});
				}
			}

			SummaryText =
				$"Profiler={(enabled ? "Enabled" : "Disabled")} / " +
				$"Allocations={allocationCount.ToString(CultureInfo.InvariantCulture)} / " +
				$"Total={FormatBytes(totalBytes)} / " +
				$"Displayed={Allocations.Count.ToString(CultureInfo.InvariantCulture)} / " +
				$"Truncated={truncatedCount.ToString(CultureInfo.InvariantCulture)}";
			StatusText = "Memory profiler snapshot updated.";
		}

		private static uint ParseUInt32(string value)
		{
			return uint.TryParse(value, NumberStyles.Integer, CultureInfo.InvariantCulture, out uint parsed) ? parsed : 0;
		}

		private static string FormatBytes(uint bytes)
		{
			const double KiB = 1024.0;
			const double MiB = KiB * 1024.0;
			if (bytes >= MiB)
			{
				return (bytes / MiB).ToString("F2", CultureInfo.InvariantCulture) + " MiB";
			}
			if (bytes >= KiB)
			{
				return (bytes / KiB).ToString("F2", CultureInfo.InvariantCulture) + " KiB";
			}
			return bytes.ToString(CultureInfo.InvariantCulture) + " B";
		}

		public override void Dispose()
		{
			if (_disposed)
			{
				return;
			}

			_refreshTimer.Stop();
			_disposed = true;
		}
	}
