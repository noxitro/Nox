// Copyright (c) 2023-2026 noxitro
// SPDX-License-Identifier: MIT

namespace Core.UI.ViewModels;

	public abstract class AssetViewModel : NoxUI.ViewModelBase
	{

	}

	public class AssetViewModel<T> : AssetViewModel
	{
		public T Asset { get; }
		public AssetViewModel(T asset)
		{
			Asset = asset;
		}
	}
