// Copyright (c) 2023-2026 noxitro
// SPDX-License-Identifier: MIT

namespace Core.UI;

	public enum CoreDiagnosticsViewKind
	{
		EngineSystemGraph,
		RemoteInstances,
		MemoryProfiler,
	}

	public static class CoreDiagnosticsViewService
	{
		private static Action<CoreDiagnosticsViewKind>? _show;

		public static void Register(Action<CoreDiagnosticsViewKind> show)
		{
			_show = show;
		}

		public static void Unregister(Action<CoreDiagnosticsViewKind> show)
		{
			if (_show == show)
			{
				_show = null;
			}
		}

		public static void Show(CoreDiagnosticsViewKind kind)
		{
			_show?.Invoke(kind);
		}
	}
