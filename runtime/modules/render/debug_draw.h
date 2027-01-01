// Copyright (c) 2023-2026 noxitro
// SPDX-License-Identifier: MIT

/// @file	debug_draw.h
/// @brief	debug_draw
#pragma once

#if NOX_DEVELOP

namespace nox::render::debug
{
	enum class DebugDrawOption : nox::uint32
	{
		None,
		ZTest,
		ZWrite,
	};
}

namespace nox::render::services
{
	class DebugDraw final : public nox::Service<DebugDraw>
	{
		NOX_ECS_DECLARE_VERIFY(DebugDraw);
	public:

		void DrawLine(const nox::Float3& start, const nox::Float3& end, nox::Color color, nox::render::debug::DebugDrawOption option = nox::render::debug::DebugDrawOption::None);

	private:
		void Init();
		void Update();
		void Terminate();

	public:
		static constexpr PhaseInit kPhaseInit{ &DebugDraw::Init };
		static constexpr PhaseUpdate kPhaseUpdate{ &DebugDraw::Update };
		static constexpr PhaseTerminate kPhaseTerminate{ &DebugDraw::Terminate };

		static const nox::NodeDescriptor& GetNodeDescriptor()noexcept;
	};
}

#endif // NOX_DEVELOP