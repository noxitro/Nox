//	Copyright (c) 2023-2026 noxitro
//	SPDX-License-Identifier: MIT

///	@file	world_registery.cpp
///	@brief	world_registery
#include	"pch.h"
#include	"world_registery.h"

#include	"service_container.h"

void nox::WorldRegistery::RegisterService(const nox::reflection::Type& type, nox::detail::ServiceBase& service, void(*const destroy)(nox::detail::ServiceBase&))
{
	service_container_.Register(type, service, destroy);
}
