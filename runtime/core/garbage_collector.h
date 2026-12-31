//	Copyright (c) 2023-2026 noxitro
//	SPDX-License-Identifier: MIT

///	@file	garbage_collector.h
///	@brief	garbage_collector
#pragma once
#include	"service.h"
#include	"ecs_definitions.h"

namespace nox
{
	class Object;
}

namespace nox::services
{
	/// @brief		参照が無くなったObjectを破棄するService
	/// @details	参照が無くなったら登録し、登録から2回目のUpdateで破棄する。それまでに生ポインタからまた参照されたObjectは破棄しない。
	class GarbageCollector final : public nox::Service<GarbageCollector>
	{
		NOX_ECS_DECLARE_VERIFY(GarbageCollector);
	public:
		/// @brief	参照が無くなったObjectを登録する。nox::Objectだけが、登録済みの印を付けてから呼ぶ
		/// @details	Initの前とTerminateの後は、遅らせずにその場で破棄する。どのスレッドから、Terminateと同時に呼んでもよい
		static void	Register(nox::Object& managed_object)noexcept;

	private:
		void Init();
		void Update();
		void Terminate();
	public:
		static constexpr PhaseInit kPhaseInit{ &GarbageCollector::Init };
		static constexpr PhaseUpdate kPhaseUpdate{ &GarbageCollector::Update };
		static constexpr PhaseTerminate kPhaseTerminate{ &GarbageCollector::Terminate };

		static const nox::NodeDescriptor& GetNodeDescriptor()noexcept;
	private:
		class Impl;
		static inline constinit Impl* impl_ = nullptr;
	};
}