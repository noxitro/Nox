// Copyright (c) 2023-2026 noxitro
// SPDX-License-Identifier: MIT

namespace Core;

	public enum SelectionKind : byte
	{
		None,
		HierarchyNode,
		Asset,
	}

	public readonly record struct SelectionInfo(
		SelectionKind Kind,
		object? Value,
		string DisplayName,
		string Description);

	public sealed class SelectionService
	{
		#region 非公開フィールド
		private EventHandler? _changed;
		#endregion

		#region 公開プロパティ
		public SelectionInfo Current { get; private set; } = new(SelectionKind.None, null, "Nothing selected", string.Empty);
		public event EventHandler? Changed
		{
			add => _changed += value;
			remove => _changed -= value;
		}
		#endregion

		public void SelectHierarchyNode(SceneHierarchyNode? node)
		{
			if (node == null)
			{
				Clear();
				return;
			}

			Current = new SelectionInfo(
				SelectionKind.HierarchyNode,
				node,
				node.Name,
				node.Kind.ToString());
			_changed?.Invoke(this, EventArgs.Empty);
		}

		public void SelectAsset(ProjectAsset? asset)
		{
			if (asset == null)
			{
				Clear();
				return;
			}

			Current = new SelectionInfo(
				SelectionKind.Asset,
				asset,
				asset.Name,
				asset.RelativePath);
			_changed?.Invoke(this, EventArgs.Empty);
		}

		public void Clear()
		{
			Current = new SelectionInfo(SelectionKind.None, null, "Nothing selected", string.Empty);
			_changed?.Invoke(this, EventArgs.Empty);
		}
	}
