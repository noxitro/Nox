// Copyright (c) 2023-2026 noxitro
// SPDX-License-Identifier: MIT

/// @file	dev_graphic.h
/// @brief	開発用デバッグ描画
#pragma once
#include	"../service.h"
#include	"../ecs_definitions.h"

namespace nox::dev::services
{
	class DebugDraw final : public nox::Service<DebugDraw>
	{
		NOX_ECS_DECLARE_VERIFY(DebugDraw);
	private:
		void Init();
		void Update();
		void Terminate();
	public:
//		void DrawPoint(const nox::Float3& position, const nox::Color color, nox::float_t size = 1.0f);

	public:
		static constexpr PhaseInit kPhaseInit{ &DebugDraw::Init };
		static constexpr PhaseUpdate kPhaseUpdate{ &DebugDraw::Update };
		static constexpr PhaseTerminate kPhaseTerminate{ &DebugDraw::Terminate };

		static const nox::NodeDescriptor& GetNodeDescriptor()noexcept;
	};
}