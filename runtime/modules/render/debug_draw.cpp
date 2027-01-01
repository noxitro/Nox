// Copyright (c) 2023-2026 noxitro
// SPDX-License-Identifier: MIT

/// @file	debug_draw.cpp
/// @brief	debug_draw
#include "pch.h"
#include "debug_draw.h"

#if NOX_DEVELOP
#include	"renderer.h"

void nox::render::services::DebugDraw::Init()
{
}

void nox::render::services::DebugDraw::Update()
{
}

void nox::render::services::DebugDraw::Terminate()
{
}

const nox::NodeDescriptor& nox::render::services::DebugDraw::GetNodeDescriptor()noexcept
{
	//	TODO: Renderer との前後関係は RunAfter / RunBefore で書く
	return node_descriptor_v<
		Register<kPhaseInit>,
		Register<kPhaseUpdate>,
		Register<kPhaseTerminate>
	>;
}

void nox::render::services::DebugDraw::DrawLine(const nox::Float3& start, const nox::Float3& end, nox::Color color, nox::render::debug::DebugDrawOption option)
{

}

#endif // NOX_DEVELOP
