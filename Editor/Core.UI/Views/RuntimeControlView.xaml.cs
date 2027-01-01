// Copyright (c) 2023-2026 noxitro
// SPDX-License-Identifier: MIT

namespace Core.UI.Views;

	/// <summary>
	/// RuntimeControlView.xaml の相互作用ロジック
	/// </summary>
	public partial class RuntimeControlView : System.Windows.Controls.UserControl
	{
		public RuntimeControlView()
		{
			InitializeComponent();

		//	DataContext = NoxUI.ServiceLocator.Resolve<Core.UI.ViewModels.RuntimeControlViewModel>();
		}
	}
