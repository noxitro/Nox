// Copyright (c) 2023-2026 noxitro
// SPDX-License-Identifier: MIT

/// @file	service.cpp
/// @brief	service
#include "pch.h"
#include "service.h"

#include "world.h"

nox::detail::ServiceBase* nox::detail::FindService(const nox::World& world, const nox::reflection::Type& type)noexcept
{
	return world.GetService(type);
}
