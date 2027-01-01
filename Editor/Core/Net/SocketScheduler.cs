// Copyright (c) 2023-2026 noxitro
// SPDX-License-Identifier: MIT

namespace Core.Net;

public class SocketScheduler : Core.EngineSystem
	{
		public static readonly Core.SystemPhaseTerminate<SocketScheduler> TerminatePhase = new(nameof(Stop), static engineSystem => engineSystem.Stop());

		#region 非公開フィールド
		private readonly List<Core.Net.Client> _clientList = new();
		private readonly List<(Core.Net.Client Client, bool isAdd)> _reqClientList = new();
		private readonly Nox.LockObject _lockClientList = new();

		private bool _isStopped = false;
		#endregion

		#region 公開プロパティ
		public long UpdateCount { get; private set; }
		public int ClientCount => _clientList.Count;
		public int PendingClientRequestCount => _reqClientList.Count;
		public string LastError { get; private set; } = string.Empty;
		#endregion

		#region 公開メソッド
		public SocketScheduler()
		{
			var task = Nox.Threading.Tasks.Task.Run(Update);
		}

		public override Core.PhaseRegister[] GetPhaseRegisterList()
		{
			return
			[
				Core.PhaseRegister.Create(TerminatePhase, this),
			];
		}

		public void RegisterClient(Core.Net.Client client)
		{
			lock(_lockClientList)
			{
				_reqClientList.Add((client, true));
			}
		}

		public void UnregisterClient(Core.Net.Client client)
		{
			lock(_lockClientList)
			{
				_reqClientList.Add((client, false));
			}
		}
		#endregion

		#region 非公開メソッド

		private void Update()
		{
			while (_isStopped == false)
			{
				try
				{
					UpdateCount++;
					if (_reqClientList.Count > 0)
					{
						lock (_lockClientList)
						{
							foreach (var req in _reqClientList)
							{
								if (req.isAdd)
								{
									_clientList.Add(req.Client);
								}
								else
								{
									_clientList.Remove(req.Client);
								}
							}

							_reqClientList.Clear();
						}
					}

					foreach(Client client in _clientList)
					{
						client.Connection();
						client.Update();
					}
				}
				catch (Exception ex)
				{
					LastError = $"{ex.GetType().Name}: {ex.Message}";
					Nox.LogTrace.ErrorLine<Core.LogId.Net>("SocketScheduler update failed: {0}", ex);
				}

				Thread.Sleep(1);
			}
		}

		private void Stop()
		{
			_isStopped = true;
		}

		#endregion
	}
