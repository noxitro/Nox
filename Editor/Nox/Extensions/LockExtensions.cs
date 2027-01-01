// Copyright (c) 2023-2026 noxitro
// SPDX-License-Identifier: MIT

namespace Nox.Extensions;

	public static class LockExtensions
	{
		public readonly ref struct ReadLockScope : IDisposable
		{
			private readonly System.Threading.ReaderWriterLockSlim _lock;
			public ReadLockScope(System.Threading.ReaderWriterLockSlim lock_)
			{
				_lock = lock_;
				_lock.EnterReadLock();
			}
			readonly void IDisposable.Dispose() => _lock.ExitReadLock();
		}

		public readonly ref struct WriteLockScope : IDisposable
		{
			private readonly System.Threading.ReaderWriterLockSlim _lock;
			public WriteLockScope(System.Threading.ReaderWriterLockSlim lock_)
			{
				_lock = lock_;
				_lock.EnterWriteLock();
			}
			readonly void IDisposable.Dispose() => _lock.ExitWriteLock();
		}

		public static ReadLockScope ReadLock(this System.Threading.ReaderWriterLockSlim self)
				=> new ReadLockScope(self);

		public static WriteLockScope WriteLock(this System.Threading.ReaderWriterLockSlim self)
			=> new WriteLockScope(self);
	}
