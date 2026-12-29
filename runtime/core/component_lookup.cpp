//	Copyright (c) 2023-2026 noxitro
//	SPDX-License-Identifier: MIT

///	@file	component_lookup.cpp
///	@brief	component_lookup
#include	"pch.h"
#include	"component_lookup.h"
#include	"world.h"

const void* nox::detail::FindComponent(const nox::World& world, const nox::Entity entity, const nox::ComponentId component_id)noexcept
{
	return world.GetComponent(entity, component_id);
}
