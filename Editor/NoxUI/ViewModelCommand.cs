// Copyright (c) 2023-2026 noxitro
// SPDX-License-Identifier: MIT

using System.Windows.Input;

namespace NoxUI;

	/// <summary>
	/// ICommand 実装。CommunityToolkit.Mvvm の RelayCommand を内包し、
	/// MVVM ツールキットへの依存を NoxUI の中に閉じ込める。
	/// RelayCommand は sealed なので継承ではなく委譲で包む。
	/// </summary>
	public class ViewModelCommand : ICommand
	{
		private readonly CommunityToolkit.Mvvm.Input.RelayCommand _inner;

		public ViewModelCommand(Action executeMethod)
		{
			_inner = new(executeMethod);
		}

		public ViewModelCommand(Action executeMethod, Func<bool> canExecuteMethod)
		{
			_inner = new(executeMethod, canExecuteMethod);
		}

		public event EventHandler? CanExecuteChanged
		{
			add => _inner.CanExecuteChanged += value;
			remove => _inner.CanExecuteChanged -= value;
		}

		public bool CanExecute(object? parameter) => _inner.CanExecute(parameter);

		public void Execute(object? parameter) => _inner.Execute(parameter);

		/// <summary>引数を取らないコマンド向けの短縮形。</summary>
		public bool CanExecute() => _inner.CanExecute(null);

		/// <summary>引数を取らないコマンド向けの短縮形。</summary>
		public void Execute() => _inner.Execute(null);

		/// <summary>CanExecute の再評価を要求する。RelayCommand.NotifyCanExecuteChanged と同じ。</summary>
		public void RaiseCanExecuteChanged() => _inner.NotifyCanExecuteChanged();
	}
