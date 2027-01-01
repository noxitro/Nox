// Copyright (c) 2023-2026 noxitro
// SPDX-License-Identifier: MIT

namespace Nox;

	public struct RingBuffer<T> : IEnumerable<T>
	{
		#region 非公開フィールド
		private readonly T[] _buffer;
		private int _head = 0;
		private int _tail = 0;
		#endregion

		#region プロパティ
		public readonly int Mask => _buffer.Length - 1;
		public readonly int Count => _buffer.Length;

		public readonly ref T this[int index]
		{
			get
			{
				return ref _buffer[(index + _head) & Mask];
			}
		}
		#endregion

		#region 公開メソッド
		public RingBuffer(int capacity)
		{
			_buffer = new T[capacity];
		}

		public void Add(T value)
		{
			_buffer[_head++] = value;
		}

		public IEnumerator<T> GetEnumerator()
		{
			if (_head <= _tail)
			{
				for (int i = _head; i < _tail; ++i)
				{
					yield return _buffer[i];
				}
			}
			else
			{
				for (int i = _head; i < _buffer.Length; ++i)
				{
					yield return _buffer[i];
				}
				for (int i = 0; i < _tail; ++i)
				{
					yield return _buffer[i];
				}
			}
		}

		System.Collections.IEnumerator System.Collections.IEnumerable.GetEnumerator()
		{
			return this.GetEnumerator();
		}
		#endregion
	}
