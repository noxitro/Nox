//	Copyright (c) 2023-2026 noxitro
//	SPDX-License-Identifier: MIT

///	@file	socket_scheduler.h
///	@brief	socket_scheduler
#pragma once
#include	"../../service.h"
#include	"../../ecs_definitions.h"
#include	"dev_net_definition.h"
//	RegisterEntity / UnregisterEntity のリフレクション生成コードは引数の完全型を要求する。
//	前方宣言だけだと、editor_remote_server.h (NOX_DEVELOP 限定) 経由で server.h / client.h が
//	来ない Master 構成で不完全型のまま参照されて壊れるので、ここで直接取り込む。
#include	"server.h"
#include	"client.h"

namespace nox::dev::net
{
	class SocketScheduler final : public nox::Service<SocketScheduler>
	{
		NOX_ECS_DECLARE_VERIFY(SocketScheduler);
		friend struct SocketSchedulerDetail;
	private:
		struct Impl;
	public:
		SocketScheduler();
		~SocketScheduler();

		void	RegisterEntity(nox::dev::net::Server& entity);
		void	RegisterEntity(nox::dev::net::Client& entity);

		void	UnregisterEntity(nox::dev::net::Server& entity);
		void	UnregisterEntity(nox::dev::net::Client& entity);

	private:
		void	Init();
		void	Terminate();

		/// @brief ソケット監視スレッドの本体。Terminateまで回り続ける
		void	UpdateTask();
		void	DoConnectionServerClient();
	public:
		static constexpr PhaseInit kPhaseInit{ &SocketScheduler::Init };
		static constexpr PhaseTerminate kPhaseTerminate{ &SocketScheduler::Terminate };

		static const nox::NodeDescriptor& GetNodeDescriptor()noexcept;
	private:
		nox::Vector<std::reference_wrapper<Server>>	server_list_;
		nox::Vector<std::tuple<std::reference_wrapper<Server>, bool>> pending_server_list_;

		nox::Vector<std::reference_wrapper<Client>>	client_list_;

		nox::Thread thread_;
		nox::Mutex mutex_server_list_;
		std::atomic_bool is_kill_;
	};
}