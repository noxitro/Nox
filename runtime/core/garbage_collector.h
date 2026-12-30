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
	class GarbageCollector final : public nox::Service<GarbageCollector>
	{
		NOX_ECS_DECLARE_VERIFY(GarbageCollector);
	public:
		static void	Register(nox::Object& managed_object);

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