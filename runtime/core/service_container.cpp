//	Copyright (c) 2023-2026 noxitro
//	SPDX-License-Identifier: MIT

///	@file	service_container.cpp
///	@brief	service_container
#include	"pch.h"
#include	"service_container.h"
#include	"service.h"

nox::ServiceContainer::~ServiceContainer()
{
	for (const Entry& entry : entries_ | std::views::reverse)
	{
		entry.destroy(*entry.service);
	}
}

nox::detail::ServiceBase* nox::ServiceContainer::Get(const nox::reflection::Type& type)const noexcept
{
	if (const auto it = services_.find(&type); it != services_.end())
	{
		return it->second;
	}
	if (const auto it = interface_to_service_.find(&type); it != interface_to_service_.end())
	{
		return it->second;
	}
	return nullptr;
}

void nox::ServiceContainer::Register(const nox::reflection::Type& interface_type, const nox::reflection::Type& service_type, nox::detail::ServiceBase& service, const DestroyFunction destroy)
{
	NOX_ASSERT(interface_to_service_.find(&interface_type) == interface_to_service_.end(), u8"すでに登録済みのサービスです:{0}", interface_type.GetTypeName());
	Register(service_type, service, destroy);
	interface_to_service_.emplace(&interface_type, &service);
}

void nox::ServiceContainer::Register(const nox::reflection::Type& service_type, nox::detail::ServiceBase& service, const DestroyFunction destroy)
{
	NOX_ASSERT(services_.find(&service_type) == services_.end(), u8"すでに登録済みのサービスです:{0}", service_type.GetTypeName());
	services_.emplace(&service_type, &service);
	entries_.emplace_back(Entry{ .service = &service, .destroy = destroy });
}