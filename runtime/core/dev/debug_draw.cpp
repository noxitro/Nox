// Copyright (c) 2023-2026 noxitro
// SPDX-License-Identifier: MIT

/// @file	dev_graphic.cpp
/// @brief	dev_graphic
#include "pch.h"
#include "debug_draw.h"

#include	"../node_descriptor.h"

void nox::dev::DebugDraw::Init()
{
}

void nox::dev::DebugDraw::Update()
{
}

void nox::dev::DebugDraw::Terminate()
{
}

const nox::NodeDescriptor& nox::dev::DebugDraw::GetNodeDescriptor()noexcept
{
	return node_descriptor_v<
		Register<kPhaseInit>,
		Register<kPhaseUpdate>,
		Register<kPhaseTerminate>
	>;
}
