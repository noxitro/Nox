// Copyright (c) 2023-2026 noxitro
// SPDX-License-Identifier: MIT

namespace Nox.Utility;

	/// <summary>
	/// ゼロアロケーション版 ScopeExit。
	/// delegate* を使うため、アクションは静的メソッドである必要があります。
	/// </summary>
	public unsafe ref struct ScopeExit<T> : IDisposable
	{
		public ScopeExit(T state, delegate* managed<T, void> action)
		{
			_state = state;
			_action = action;
		}

		readonly void IDisposable.Dispose() => _action(_state);

		private readonly T _state;
		private readonly delegate* managed<T, void> _action;
	}
