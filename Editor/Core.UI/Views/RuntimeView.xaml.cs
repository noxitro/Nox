// Copyright (c) 2023-2026 noxitro
// SPDX-License-Identifier: MIT

namespace Core.UI.Views;

	/// <summary>
	/// RuntimeView.xaml の相互作用ロジック
	/// </summary>
	public partial class RuntimeView : System.Windows.Controls.UserControl
	{
		public RuntimeView()
		{
			#if DEBUG
			if (System.ComponentModel.DesignerProperties.GetIsInDesignMode(this))
			{
				return;
			}
#endif
			InitializeComponent();
		}
	}
