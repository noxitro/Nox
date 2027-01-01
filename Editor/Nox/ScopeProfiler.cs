// Copyright (c) 2023-2026 noxitro
// SPDX-License-Identifier: MIT

namespace Nox;

	public readonly struct ScopeProfiler : System.IDisposable
	{
		private readonly System.Diagnostics.Stopwatch _stopwatch = new();
		public string Tag { private get; init; } = "Unknown";

		public ScopeProfiler()
		{
			_stopwatch.Start();
		}

		public ScopeProfiler(string tag) : this()
		{
			Tag = tag;
		}

		void System.IDisposable.Dispose()
		{
			Nox.LogTrace.InfoLine<Nox.LogId.Unknown>( $"[{Tag}]{_stopwatch.ElapsedMilliseconds.ToString()}ms");
			_stopwatch.Stop();

		}
	}

	public readonly struct ScopeProfiler<T> : System.IDisposable where T : struct, Nox.LogId.ILogId<T>
	{
		private readonly System.Diagnostics.Stopwatch _stopwatch = new();
		public string Tag { private get; init; } = "Unknown";

		public ScopeProfiler()
		{
			_stopwatch.Start();
		}

		public ScopeProfiler(string tag) : this()
		{
			Tag = tag;
		}

		void System.IDisposable.Dispose()
		{
			Nox.LogTrace.InfoLine<T>($"[{Tag}]{_stopwatch.ElapsedMilliseconds.ToString()}ms"); 
			_stopwatch.Stop();
		}
	}
