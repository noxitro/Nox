// Copyright (c) 2023-2026 noxitro
// SPDX-License-Identifier: MIT

namespace Nox.Utility;

	public ref struct ParallelExecuteCheckScope : IDisposable
	{
		public ParallelExecuteCheckScope(ref ParallelExecuteChecker checker)
		{
			_checker = ref checker;
			_checker.Enter();
		}
		void IDisposable.Dispose()
		{
			_checker.Exit();
		}
		private readonly ref ParallelExecuteChecker _checker;
	}

	public struct ParallelExecuteChecker
	{
		public ParallelExecuteChecker() { }

		public void Enter()
		{
			if (System.Threading.Interlocked.Increment(ref _counter) > 1)
			{
				System.Threading.Interlocked.Decrement(ref _counter);
				Nox.LogTrace.ErrorLine<Nox.LogId.Kernel>($"並列実行を検知しました:\n{Environment.StackTrace}");
			}
		}

		public void Exit()
		{
			System.Threading.Interlocked.Decrement(ref _counter);
		}

		private int _counter = 0;
	}

	public ref struct ReadParallelExecuteCheckScope : System.IDisposable
	{
		public ReadParallelExecuteCheckScope(ref RWParallelExecuteChecker checker)
		{
			_checker = ref checker;
			_checker.EnterRead();
		}
		readonly void IDisposable.Dispose()
		{
			_checker.ExitRead();
		}
		private readonly ref RWParallelExecuteChecker _checker;
	}

	public ref struct WriteParallelExecuteCheckScope : System.IDisposable
	{
		public WriteParallelExecuteCheckScope(ref RWParallelExecuteChecker checker)
		{
			_checker = ref checker;
			_checker.EnterWrite();
		}
		readonly void IDisposable.Dispose()
		{
			_checker.ExitWrite();
		}
		private readonly ref RWParallelExecuteChecker _checker;
	}

	public struct RWParallelExecuteChecker
	{
		public RWParallelExecuteChecker() { }
		public void EnterRead()
		{
			System.Threading.Interlocked.Increment(ref _readCounter);
		}
		public void ExitRead()
		{
			System.Threading.Interlocked.Decrement(ref _readCounter);
		}
		public void EnterWrite()
		{
			if (System.Threading.Interlocked.Increment(ref _writeCounter) > 1 || _readCounter > 0)
			{
				System.Threading.Interlocked.Decrement(ref _writeCounter);
				Nox.LogTrace.ErrorLine<Nox.LogId.Kernel>($"並列実行を検知しました:\n{Environment.StackTrace}");
			}
		}
		public void ExitWrite()
		{
			System.Threading.Interlocked.Decrement(ref _writeCounter);
		}
		private int _readCounter = 0;
		private int _writeCounter = 0;
	}

	public static class ParallelExecuteCheckerExtensions
	{
		public static ParallelExecuteCheckScope EnterScope(ref this ParallelExecuteChecker checker)
		{
			return new ParallelExecuteCheckScope(ref checker);
		}

		public static ReadParallelExecuteCheckScope EnterReadScope(ref this RWParallelExecuteChecker checker)
		{
			return new ReadParallelExecuteCheckScope(ref checker);
		}

		public static WriteParallelExecuteCheckScope EnterWriteScope(ref this RWParallelExecuteChecker checker)
		{
			return new WriteParallelExecuteCheckScope(ref checker);
		}
	}
