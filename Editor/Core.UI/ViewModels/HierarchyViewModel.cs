// Copyright (c) 2023-2026 noxitro
// SPDX-License-Identifier: MIT

using System.Collections.ObjectModel;

namespace Core.UI.ViewModels;

	public sealed class HierarchyNodeViewModel : NoxUI.ViewModelBase
	{
		#region 公開プロパティ
		public Core.SceneHierarchyNode Model { get; }
		public ObservableCollection<HierarchyNodeViewModel> Children { get; } = new();
		public string Name
		{
			get => field;
			private set => SetProperty(ref field, value);
		}
		public string Kind => Model.Kind.ToString();
		public int ChildCount => Model.Children.Count;
		public string EditingName
		{
			get => field;
			set => SetProperty(ref field, value);
		}
		public bool IsRenaming
		{
			get => field;
			set => SetProperty(ref field, value);
		}
		public string Icon => Model.Kind switch
		{
			Core.SceneHierarchyNodeKind.SceneNode => "",
			Core.SceneHierarchyNodeKind.GroupNode => "",
			_ => "",
		};
		#endregion

		public HierarchyNodeViewModel(Core.SceneHierarchyNode model, string keyword = "")
		{
			Model = model;
			Name = model.Name;
			EditingName = Name;
			foreach (Core.SceneHierarchyNode child in model.Children.Where(child => MatchesFilter(child, keyword)))
			{
				Children.Add(new HierarchyNodeViewModel(child, keyword));
			}
		}

		public void BeginRename()
		{
			EditingName = Name;
			IsRenaming = true;
		}

		public void CancelRename()
		{
			EditingName = Name;
			IsRenaming = false;
		}

		public static bool MatchesFilter(Core.SceneHierarchyNode node, string keyword)
		{
			if (string.IsNullOrWhiteSpace(keyword))
			{
				return true;
			}

			return node.Name.Contains(keyword, StringComparison.OrdinalIgnoreCase) ||
				node.Kind.ToString().Contains(keyword, StringComparison.OrdinalIgnoreCase) ||
				node.Children.Any(child => MatchesFilter(child, keyword));
		}
	}

	public class HierarchyViewModel : NoxUI.ViewModelBase, IDisposable
	{
		#region 非公開フィールド
		private readonly Core.Workspace _workspace;
		private readonly Core.SceneHierarchyManager _sceneHierarchy;
		private readonly Core.SelectionService _selection;
		private readonly InspectorSyncSettings _syncSettings;
		private NoxUI.ViewModelCommand? _addRootEntityNodeCommand;
		private NoxUI.ViewModelCommand? _addRootGroupNodeCommand;
		private NoxUI.ViewModelCommand? _addChildEntityNodeCommand;
		private NoxUI.ViewModelCommand? _addChildGroupNodeCommand;
		private NoxUI.ViewModelCommand? _deleteSelectedCommand;
		private NoxUI.ViewModelCommand? _refreshCommand;
		private NoxUI.ViewModelCommand? _saveSceneCommand;
		private NoxUI.ViewModelCommand? _manualSyncCommand;
		private NoxUI.ViewModelCommand? _renameSelectedCommand;
		private Core.SceneHierarchyNode? _pendingSelectedNode;
		private bool _disposed;
		#endregion

		#region 公開プロパティ
		public ObservableCollection<HierarchyNodeViewModel> RootNodes { get; } = new();

		public string SearchKeyword
		{
			get => field;
			set
			{
				if (SetProperty(ref field, value))
				{
					Refresh();
				}
			}
		} = string.Empty;

		public HierarchyNodeViewModel? SelectedNode
		{
			get => field;
			set
			{
				if (SetProperty(ref field, value))
				{
					_selection.SelectHierarchyNode(value?.Model);
					RaisePropertyChanged(nameof(SelectedNodeSummary));
					RaisePropertyChanged(nameof(SelectedNodePath));
					RaisePropertyChanged(nameof(SelectedNodeName));
					_addChildEntityNodeCommand?.RaiseCanExecuteChanged();
					_deleteSelectedCommand?.RaiseCanExecuteChanged();
					_renameSelectedCommand?.RaiseCanExecuteChanged();
				}
			}
		}

		public string SelectedNodeName
		{
			get => SelectedNode?.Model.Name ?? string.Empty;
			set
			{
				if (SelectedNode == null)
				{
					return;
				}

				_sceneHierarchy.Rename(SelectedNode.Model, value);
				RaisePropertyChanged();
				RaisePropertyChanged(nameof(SelectedNodeSummary));
				RaisePropertyChanged(nameof(SelectedNodePath));
			}
		}

		public string SelectedNodeSummary => SelectedNode == null
			? "Select a scene object to inspect it."
			: $"{SelectedNode.Name} ({SelectedNode.Kind}) / Children: {SelectedNode.ChildCount}";
		public string SelectedNodePath => SelectedNode == null ? string.Empty : BuildNodePath(SelectedNode.Model);
		public string NodeCountText => $"{CountVisibleNodes()} visible";
		public ObservableCollection<InspectorSyncIntervalOption> AutoSyncOptions => _syncSettings.Options;
		public InspectorSyncIntervalOption SelectedAutoSyncOption
		{
			get => _syncSettings.SelectedOption;
			set
			{
				_syncSettings.SelectedOption = value;
				RaisePropertyChanged();
				RaisePropertyChanged(nameof(IsManualSync));
				_manualSyncCommand?.RaiseCanExecuteChanged();
			}
		}
		public bool IsManualSync => _syncSettings.IsManual;

		public NoxUI.ViewModelCommand AddRootEntityNodeCommand => _addRootEntityNodeCommand ??= new(AddRootEntityNode);
		public NoxUI.ViewModelCommand AddRootGroupNodeCommand => _addRootGroupNodeCommand ??= new(AddRootGroupNode);
		public NoxUI.ViewModelCommand AddChildEntityNodeCommand => _addChildEntityNodeCommand ??= new(AddChildEntityNode, CanAddChildEntityNode);
		public NoxUI.ViewModelCommand AddChildGroupNodeCommand => _addChildGroupNodeCommand ??= new(AddChildGroupNode, CanAddChildEntityNode);
		public NoxUI.ViewModelCommand DeleteSelectedCommand => _deleteSelectedCommand ??= new(DeleteSelected, CanDeleteSelected);
		public NoxUI.ViewModelCommand RefreshCommand => _refreshCommand ??= new(Refresh);
		public NoxUI.ViewModelCommand SaveSceneCommand => _saveSceneCommand ??= new(SaveScene);
		public NoxUI.ViewModelCommand ManualSyncCommand => _manualSyncCommand ??= new(ManualSync, () => IsManualSync);
		public NoxUI.ViewModelCommand RenameSelectedCommand => _renameSelectedCommand ??= new(BeginRenameSelected, CanRenameSelected);
		#endregion

		public HierarchyViewModel()
		{
			_workspace = Core.StudioManager.Instance.Workspace;
			_sceneHierarchy = _workspace.SceneHierarchy;
			_selection = _workspace.Selection;
			_syncSettings = InspectorSyncSettings.Instance;
			_syncSettings.Changed += OnSyncSettingsChanged;
			_sceneHierarchy.Changed += OnSceneHierarchyChanged;
			Refresh();
		}

		#region 非公開メソッド
		private void AddRootEntityNode()
		{
			SelectedNode = new HierarchyNodeViewModel(_sceneHierarchy.AddEntityNode(CreateUniqueName("EntityNode")));
		}

		private void AddRootGroupNode()
		{
			SelectedNode = new HierarchyNodeViewModel(_sceneHierarchy.AddGroupNode(CreateUniqueName("GroupNode")));
		}

		private bool CanAddChildEntityNode()
		{
			return SelectedNode != null;
		}

		private void AddChildEntityNode()
		{
			if (SelectedNode == null)
			{
				return;
			}

			SelectedNode = new HierarchyNodeViewModel(_sceneHierarchy.AddEntityNode(CreateUniqueName("EntityNode"), SelectedNode.Model));
		}

		private void AddChildGroupNode()
		{
			if (SelectedNode == null)
			{
				return;
			}

			SelectedNode = new HierarchyNodeViewModel(_sceneHierarchy.AddGroupNode(CreateUniqueName("GroupNode"), SelectedNode.Model));
		}

		private bool CanDeleteSelected()
		{
			return SelectedNode != null && SelectedNode.Model.Kind != Core.SceneHierarchyNodeKind.SceneNode;
		}

		private void DeleteSelected()
		{
			if (SelectedNode == null)
			{
				return;
			}

			int descendantCount = CountNodes(SelectedNode.Model) - 1;
			string descendantWarning = descendantCount == 0
				? string.Empty
				: $"\n\nThis also deletes {descendantCount} descendant node(s).";
			System.Windows.MessageBoxResult result = Core.UI.MessageBox.ShowDialog(
				$"Delete \"{SelectedNode.Name}\"?{descendantWarning}\n\nThis action cannot be undone.",
				"Delete hierarchy node",
				System.Windows.MessageBoxImage.Warning,
				System.Windows.MessageBoxButton.YesNo);
			if (result != System.Windows.MessageBoxResult.Yes)
			{
				return;
			}

			Core.SceneHierarchyNode? parent = SelectedNode.Model.Parent;
			if (_sceneHierarchy.Remove(SelectedNode.Model))
			{
				SelectedNode = parent == null || parent.Kind == Core.SceneHierarchyNodeKind.SceneNode
					? null
					: new HierarchyNodeViewModel(parent);
			}
		}

		private void Refresh()
		{
			Core.SceneHierarchyNode? selectedNode = _pendingSelectedNode ?? SelectedNode?.Model;
			_pendingSelectedNode = null;

			RootNodes.Clear();
			HierarchyNodeViewModel? selectedViewModel = null;
			foreach (Core.SceneHierarchyNode node in _sceneHierarchy.SceneNodes.Where(node => HierarchyNodeViewModel.MatchesFilter(node, SearchKeyword)))
			{
				HierarchyNodeViewModel viewModel = new(node, SearchKeyword);
				RootNodes.Add(viewModel);
				selectedViewModel ??= selectedNode == null ? null : FindNode(viewModel, selectedNode);
			}

			SelectedNode = selectedViewModel;
			RaisePropertyChanged(nameof(NodeCountText));
		}

		private void OnSceneHierarchyChanged(object? sender, EventArgs e)
		{
			System.Windows.Threading.Dispatcher? dispatcher = System.Windows.Application.Current?.Dispatcher;
			if (dispatcher != null && dispatcher.CheckAccess() == false)
			{
				NoxUI.DispatcherHelper.TryBeginInvoke(dispatcher, Refresh);
				return;
			}

			_pendingSelectedNode ??= SelectedNode?.Model;
			Refresh();
			RaisePropertyChanged(nameof(SelectedNodeName));
			RaisePropertyChanged(nameof(SelectedNodeSummary));
			RaisePropertyChanged(nameof(SelectedNodePath));
		}

		private void OnSyncSettingsChanged(object? sender, EventArgs e)
		{
			RaisePropertyChanged(nameof(SelectedAutoSyncOption));
			RaisePropertyChanged(nameof(IsManualSync));
			_manualSyncCommand?.RaiseCanExecuteChanged();
		}

		private void ManualSync()
		{
			_syncSettings.RequestManualSync();
		}

		private void SaveScene()
		{
			string filePath = _sceneHierarchy.SaveScene(_workspace.AssetRootPath);
			_workspace.AssetManager.Refresh();
			Nox.LogTrace.InfoLine<Core.LogId.Runtime>($"Scene saved: {filePath}");
		}

		private string CreateUniqueName(string baseName)
		{
			int existingCount = _sceneHierarchy.SceneNodes.Sum(CountNodes);
			return $"{baseName} {existingCount + 1}";
		}

		private bool CanRenameSelected()
		{
			return SelectedNode != null;
		}

		private void BeginRenameSelected()
		{
			if (SelectedNode == null)
			{
				return;
			}

			CancelRenameStates();
			SelectedNode.BeginRename();
		}

		public void CancelRename(object item)
		{
			if (item is HierarchyNodeViewModel node)
			{
				node.CancelRename();
			}
		}

		public void CommitRename(object item)
		{
			if (item is not HierarchyNodeViewModel node || node.IsRenaming == false)
			{
				return;
			}

			CommitRename(node, keepEditingOnFailure: true);
		}

		public void CompleteRenameOnFocusLoss(object item)
		{
			if (item is HierarchyNodeViewModel node)
			{
				CommitRename(node, keepEditingOnFailure: false);
			}
		}

		public void CompleteActiveRenameOnFocusLoss()
		{
			foreach (HierarchyNodeViewModel rootNode in RootNodes)
			{
				if (CompleteRenamingNode(rootNode))
				{
					return;
				}
			}
		}

		private void CancelRenameStates()
		{
			foreach (HierarchyNodeViewModel rootNode in RootNodes)
			{
				CancelRenameRecursive(rootNode);
			}
		}

		private static void CancelRenameRecursive(HierarchyNodeViewModel node)
		{
			node.CancelRename();
			foreach (HierarchyNodeViewModel child in node.Children)
			{
				CancelRenameRecursive(child);
			}
		}

		private bool CompleteRenamingNode(HierarchyNodeViewModel node)
		{
			if (node.IsRenaming)
			{
				CommitRename(node, keepEditingOnFailure: false);
				return true;
			}

			foreach (HierarchyNodeViewModel child in node.Children)
			{
				if (CompleteRenamingNode(child))
				{
					return true;
				}
			}

			return false;
		}

		private static int CountNodes(Core.SceneHierarchyNode node)
		{
			return 1 + node.Children.Sum(CountNodes);
		}

		private void CommitRename(HierarchyNodeViewModel node, bool keepEditingOnFailure)
		{
			string trimmedName = node.EditingName.Trim();
			if (string.IsNullOrWhiteSpace(trimmedName))
			{
				node.CancelRename();
				return;
			}

			try
			{
				node.IsRenaming = false;
				_pendingSelectedNode = node.Model;
				_sceneHierarchy.Rename(node.Model, trimmedName);
			}
			catch (Exception ex)
			{
				Nox.LogTrace.ErrorLine<Core.LogId.Runtime>($"Hierarchy rename failed: {node.Model.Name}, {ex}");
				Core.UI.MessageBox.ShowDialog(
					$"Failed to rename hierarchy node.\n{ex.Message}",
					"Hierarchy",
					System.Windows.MessageBoxImage.Error);
				if (keepEditingOnFailure)
				{
					node.IsRenaming = true;
					return;
				}

				node.CancelRename();
			}
		}

		private int CountVisibleNodes()
		{
			return RootNodes.Sum(CountNodeViewModels);
		}

		private static int CountNodeViewModels(HierarchyNodeViewModel node)
		{
			return 1 + node.Children.Sum(CountNodeViewModels);
		}

		private static HierarchyNodeViewModel? FindNode(HierarchyNodeViewModel root, Core.SceneHierarchyNode target)
		{
			if (ReferenceEquals(root.Model, target))
			{
				return root;
			}

			foreach (HierarchyNodeViewModel child in root.Children)
			{
				HierarchyNodeViewModel? found = FindNode(child, target);
				if (found != null)
				{
					return found;
				}
			}

			return null;
		}

		private static string BuildNodePath(Core.SceneHierarchyNode node)
		{
			if (node.Parent == null || node.Parent.Kind == Core.SceneHierarchyNodeKind.SceneNode)
			{
				return node.Name;
			}

			return $"{BuildNodePath(node.Parent)} / {node.Name}";
		}

		public override void Dispose()
		{
			if (_disposed)
			{
				return;
			}

			_syncSettings.Changed -= OnSyncSettingsChanged;
			_sceneHierarchy.Changed -= OnSceneHierarchyChanged;
			_disposed = true;
		}
		#endregion
	}
