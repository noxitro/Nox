// Copyright (c) 2023-2026 noxitro
// SPDX-License-Identifier: MIT

namespace Core;

	public sealed class RuntimeSessionManager : IDisposable
	{
		#region 非公開フィールド
		private readonly Workspace _workspace;
		private readonly List<RuntimeSession> _sessionList = new();
		private RuntimeSession? _activeSession;
		private bool _disposed;
		#endregion

		#region 公開プロパティ
		public IReadOnlyList<RuntimeSession> Sessions => _sessionList;
		public RuntimeSession? ActiveSession
		{
			get => _activeSession;
			set
			{
				if (value != null)
				{
					Nox.Util.Assert(_sessionList.Contains(value), "ActiveSession must be owned by this manager.");
				}

				_activeSession = value;
			}
		}
		#endregion

		public RuntimeSessionManager(Workspace workspace)
		{
			_workspace = workspace;
		}

		public RuntimeSession CreateSession(RuntimeSessionKind kind)
		{
			Nox.Util.Assert(_disposed == false, "RuntimeSessionManager is disposed.");

			RuntimeSession session = new(_workspace, kind);
			_sessionList.Add(session);
			_activeSession ??= session;
			return session;
		}

		public RuntimeSession GetOrCreateMainSession()
		{
			foreach (RuntimeSession session in _sessionList)
			{
				if (session.Kind == RuntimeSessionKind.Main)
				{
					_activeSession ??= session;
					return session;
				}
			}

			return CreateSession(RuntimeSessionKind.Main);
		}

		public RuntimeSession? FindMainSession()
		{
			foreach (RuntimeSession session in _sessionList)
			{
				if (session.Kind == RuntimeSessionKind.Main)
				{
					return session;
				}
			}

			return null;
		}

		public RuntimeSession GetActiveOrMainSession()
		{
			return _activeSession ?? GetOrCreateMainSession();
		}

		public bool RemoveSession(RuntimeSession session)
		{
			if (_sessionList.Remove(session) == false)
			{
				return false;
			}

			session.Dispose();
			if (_activeSession == session)
			{
				_activeSession = null;
			}
			return true;
		}

		public void Dispose()
		{
			if (_disposed)
			{
				return;
			}

			for (int i = _sessionList.Count - 1; i >= 0; --i)
			{
				_sessionList[i].Dispose();
			}

			_sessionList.Clear();
			_activeSession = null;
			_disposed = true;
		}
	}
