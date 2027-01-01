// Copyright (c) 2023-2026 noxitro
// SPDX-License-Identifier: MIT

namespace Core;

	public abstract class EngineModule
	{
  private static EngineModule? _instance;
		private readonly List<EngineSystem> _engineSystemList = new();
		private bool _finalized;

   public virtual EngineSystem[] CreateEngineSystems()
		{
			return Array.Empty<EngineSystem>();
		}

		public static EngineModule Instance => _instance ?? throw new InvalidOperationException("EngineModule is not initialized.");

		public static void CreateInstance()
		{
			_ = InstanceOrCreate;
		}

		public static void DeleteInstance()
		{
			if (_instance == null)
			{
				return;
			}

     _instance.InvokeFinalize();
			_instance = null;
		}

		private static EngineModule InstanceOrCreate
		{
			get
			{
				if (_instance == null)
				{
					_instance = new CoreModule();
				}

				return _instance;
			}
		}

		protected EngineModule()
		{
		}

		public void InvokeStart()
		{
			StudioManager.CreateInstance();
      _finalized = false;
			_engineSystemList.Clear();
			_engineSystemList.AddRange(CreateEngineSystems());

			foreach (EngineSystem engineSystem in _engineSystemList)
			{
				StudioManager.Instance.RegisterEngineSystem(engineSystem);
			}

			StudioManager.Instance.InvokeInit();
			StudioManager.Instance.InvokeStart();
		}

		public void InvokeFinalize()
		{
      if (_finalized)
			{
				return;
			}

       _finalized = true;
			StudioManager.DeleteInstance();
		}
	}


	file sealed class CoreModule : EngineModule
	{
 public CoreModule()
		{
   }

		public override EngineSystem[] CreateEngineSystems()
		{
			return
			[
				new Core.Net.SocketScheduler(),
				new Core.Runtime(),
       ];
		}
	}
