// Copyright (c) 2023-2026 noxitro
// SPDX-License-Identifier: MIT

namespace Core.UI.ViewModels;

	public abstract class ToolViewModel : Core.UI.ViewModels.DocumentViewModel
	{
		#region 公開プロパティ
		public override bool CanClose { get; } = false;
		#endregion
	}
