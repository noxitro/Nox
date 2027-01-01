// Copyright (c) 2023-2026 noxitro
// SPDX-License-Identifier: MIT

namespace Core;

	public struct StudioInfo
	{
		public string ProjectPath { get; init; }
		public string RuntimeSolutionDir { get; init; }
	}

public class StudioManager : Core.EngineSystem, Nox.ISingleton<StudioManager>
	{
		#region 非公開定数
		private const string ProjectPathEnvironmentVariableName = "NOX_STUDIO_PROJECT_PATH";
		#endregion

		#region 非公開フィールド
		private static string? _configuredProjectPath;
		private StudioInfo _studioInfo;
		private ProjectSettings _projectSettings = new();
		private Workspace _workspace;
  private readonly List<EngineSystem> _engineSystemList = new();
  private bool _terminated;
		#endregion

		#region 公開プロパティ
		public ref readonly StudioInfo StudioInfo => ref _studioInfo;
		public ProjectSettings ProjectSettings => _projectSettings;
		public Workspace Workspace => _workspace;
  public static StudioManager Instance => Nox.ISingleton<StudioManager>.Instance;
		#endregion

		#region 公開メソッド

		public static void ConfigureProjectPath(string? projectPath)
		{
			_configuredProjectPath = string.IsNullOrWhiteSpace(projectPath) ? null : Path.GetFullPath(projectPath);
		}

		public static void CreateInstance()
		{
			Nox.ISingleton<StudioManager>.CreateInstance();
		}

		public static void DeleteInstance()
		{
      Instance.InvokeTerminate();
			Nox.ISingleton<StudioManager>.DeleteInstance();
		}

		public StudioManager()
		{
			string projectPath = ResolveProjectPath();
			_projectSettings = ProjectSettings.LoadOrCreate(projectPath);
			_workspace = new Workspace(projectPath, _projectSettings);

			_studioInfo = new StudioInfo()
			{
				ProjectPath = _workspace.ProjectPath,
				RuntimeSolutionDir = _workspace.RuntimeRootPath,
			};

			RegisterEngineSystem(_workspace.AssetManager);
			RegisterEngineSystem(_workspace.SceneHierarchy);
		}

		public void RegisterEngineSystem(EngineSystem engineSystem)
		{
			_engineSystemList.Add(engineSystem);
		}

		public T GetEngineSystem<T>() where T : EngineSystem
		{
			foreach (EngineSystem engineSystem in _engineSystemList)
			{
				if (engineSystem is T typedEngineSystem)
				{
					return typedEngineSystem;
				}
			}

			throw new InvalidOperationException($"EngineSystem is not registered. Type={typeof(T).FullName}");
		}

		public IReadOnlyList<EngineSystem> GetEngineSystemList()
		{
			return _engineSystemList;
		}

		public void InvokeInit()
		{
			Invoke(SystemPhaseType.Init);
		}

		public void InvokeStart()
		{
			Invoke(SystemPhaseType.Start);
		}

		public void InvokeTerminate()
		{
      if (_terminated)
			{
				return;
			}

			_terminated = true;
			Invoke(SystemPhaseType.Terminate);
			_workspace.Dispose();
		}

		private void Invoke(SystemPhaseType phaseType)
		{
        List<PhaseRegister> phaseRegisters = _engineSystemList
				.SelectMany(system => system.GetPhaseRegisterList())
				.Where(register => register.Phase.PhaseType == phaseType)
				.ToList();

			HashSet<string> executed = new(StringComparer.Ordinal);
			while (executed.Count < phaseRegisters.Count)
			{
				bool progressed = false;
				foreach (PhaseRegister register in phaseRegisters)
				{
					if (executed.Contains(register.Phase.Name))
					{
						continue;
					}

					if (CanExecute(register, phaseRegisters, executed) == false)
					{
						continue;
					}

					register.Proc();
					executed.Add(register.Phase.Name);
					progressed = true;
				}

				if (progressed == false)
				{
					throw new InvalidOperationException($"Circular or unresolved engine system dependency detected. PhaseType={phaseType}");
				}
			}
		}

		private static bool CanExecute(PhaseRegister register, IReadOnlyList<PhaseRegister> phaseRegisters, HashSet<string> executed)
		{
			if ((register.Dependencies ?? Array.Empty<SystemPhase>()).All(dependency => executed.Contains(dependency.Name)) == false)
			{
				return false;
			}

			foreach (PhaseRegister otherRegister in phaseRegisters)
			{
				if ((otherRegister.Dependents ?? Array.Empty<SystemPhase>()).Any(dependent => dependent.Name == register.Phase.Name) &&
					executed.Contains(otherRegister.Phase.Name) == false)
				{
					return false;
				}
			}

			return true;
		}

		private static string ResolveProjectPath()
		{
			if (string.IsNullOrWhiteSpace(_configuredProjectPath) == false)
			{
				return _configuredProjectPath;
			}

			string? environmentProjectPath = Environment.GetEnvironmentVariable(ProjectPathEnvironmentVariableName);
			if (string.IsNullOrWhiteSpace(environmentProjectPath) == false)
			{
				return Path.GetFullPath(environmentProjectPath);
			}

			DirectoryInfo? directory = new(AppContext.BaseDirectory);
			while (directory != null)
			{
				string runtimeSolutionPath = Path.Combine(directory.FullName, "runtime", "runtime.sln");
				string editorPath = Path.Combine(directory.FullName, "Editor");
				if (File.Exists(runtimeSolutionPath) && Directory.Exists(editorPath))
				{
					string sandboxPath = Path.Combine(directory.FullName, "sandbox");
					return Directory.Exists(sandboxPath) ? sandboxPath : directory.FullName;
				}

				directory = directory.Parent;
			}

			DirectoryInfo baseDirectory = new(AppContext.BaseDirectory);
			Nox.Util.Assert(baseDirectory.Parent != null, "Parent directory is null");
			return baseDirectory.Parent!.FullName;
		}
    #endregion

		#region 非公開メソッド
		public override PhaseRegister[] GetPhaseRegisterList()
		{
			return Array.Empty<PhaseRegister>();
		}
		#endregion
}
