//	Copyright (c) 2023-2026 noxitro
//	SPDX-License-Identifier: MIT

///	@file	socket_scheduler.h
///	@brief	socket_scheduler
#pragma once
#include	"../../service.h"
#include	"../../ecs_definitions.h"

namespace nox::dev::net
{
	class Server;
	class Client;
}

namespace nox::dev::services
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
		nox::Vector<std::reference_wrapper<nox::dev::net::Server>>	server_list_;
		nox::Vector<std::tuple<std::reference_wrapper<nox::dev::net::Server>, bool>> pending_server_list_;

		nox::Vector<std::reference_wrapper<nox::dev::net::Client>>	client_list_;

		nox::Thread thread_;
		nox::Mutex mutex_server_list_;
		std::atomic_bool is_kill_;
	};
}