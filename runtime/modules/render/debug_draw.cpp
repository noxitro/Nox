// Copyright (c) 2023-2026 noxitro
// SPDX-License-Identifier: MIT

/// @file	debug_draw.cpp
/// @brief	debug_draw
#include "pch.h"
#include "debug_draw.h"

#if NOX_DEVELOP
#include	"renderer.h"

void nox::render::debug::DebugDraw::Init()
{
}

void nox::render::debug::DebugDraw::Update()
{
}

void nox::render::debug::DebugDraw::Terminate()
{
}

const nox::NodeDescriptor& nox::render::debug::DebugDraw::GetNodeDescriptor()noexcept
{
	//	TODO: Renderer との前後関係は RunAfter / RunBefore で書く
	return node_descriptor_v<
		Register<kPhaseInit>,
		Register<kPhaseUpdate>,
		Register<kPhaseTerminate>
	>;
}

void nox::render::debug::DebugDraw::DrawLine(const nox::Float3& start, const nox::Float3& end, nox::Color color, nox::render::debug::DebugDrawOption option)
{

}

#endif // NOX_DEVELOP
