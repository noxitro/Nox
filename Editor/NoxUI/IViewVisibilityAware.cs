// Copyright (c) 2023-2026 noxitro
// SPDX-License-Identifier: MIT

namespace NoxUI;

	/// <summary>
	/// View が見えているか (<see cref="System.Windows.UIElement.IsVisible"/>) を受け取る ViewModel。
	/// <see cref="ViewModelLocator"/> で結線した View の表示が変わるたびに呼ばれる。
	/// 閉じたドキュメントや、裏に回ったタブの View は見えていない扱いになるので、
	/// Runtime への定期的な Query など、見えている間だけ要る処理を止めるのに使う。
	/// </summary>
	public interface IViewVisibilityAware
	{
		/// <param name="isVisible">View が見えるようになったら true、見えなくなったら false。</param>
		void OnViewVisibilityChanged(bool isVisible);
	}
