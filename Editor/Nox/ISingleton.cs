// Copyright (c) 2023-2026 noxitro
// SPDX-License-Identifier: MIT

namespace Nox;

	public interface ISingleton<T>
#if DEBUG
		: IDisposable
#endif
		where T : class, ISingleton<T>, new()
	{
		#region 公開
		protected static T Instance
		{
			get
			{
				System.Diagnostics.Debug.Assert(_instance != null, "Singleton instance not initialized. Call Initialize() first.");
				return _instance;
			}
		}

		protected static bool HasInstance => _instance != null;

		protected static void CreateInstance()
		{
			System.Diagnostics.Debug.Assert(_instance == null, "Singleton instance already initialized.");
			_instance = new T();
		}

		protected static void DeleteInstance()
		{
			System.Diagnostics.Debug.Assert(_instance != null, "Singleton instance not initialized.");
			_instance = null;
		}
		#endregion

		#region 非公開
		private static T? _instance = null;

#if DEBUG
		void IDisposable.Dispose()
		{
			System.Diagnostics.Debug.Assert(_instance != null, "Singleton instance not initialized.");
			_instance = null;
		}
#endif
		#endregion
	}

	public abstract class Singleton<T>
#if DEBUG
		: IDisposable
#endif
		where T : class, new()
	{
		#region 公開
		public static T Instance
		{
			get
			{
				System.Diagnostics.Debug.Assert(_instance != null, "Singleton instance not initialized. Call Initialize() first.");
				return _instance;
			}
		}

		public static bool HasInstance => _instance != null;

		public static void CreateInstance()
		{
			System.Diagnostics.Debug.Assert(_instance == null, "Singleton instance already initialized.");
			_instance = new T();
		}

		public static void DeleteInstance()
		{
			System.Diagnostics.Debug.Assert(_instance != null, "Singleton instance not initialized.");
			_instance = null;
		}
		#endregion

		#region 非公開
		private static T? _instance = null;

#if DEBUG
		void IDisposable.Dispose()
		{
			System.Diagnostics.Debug.Assert(_instance != null, "Singleton instance not initialized.");
			_instance = null;
		}
#endif
		#endregion
	}
