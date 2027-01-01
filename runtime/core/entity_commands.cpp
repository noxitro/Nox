//	Copyright (c) 2023-2026 noxitro
//	SPDX-License-Identifier: MIT

///	@file	entity_commands.cpp
///	@brief	entity_commands
#include	"pch.h"
#include	"entity_commands.h"
#include	"world.h"

nox::Entity nox::EntityCommands::CreateEntity()
{
	const nox::Entity entity = world_.ReserveEntity();
	buffer_.commands.emplace_back(nox::detail::EntityCommand{
		.entity = entity,
		.value_offset = nox::detail::EntityCommand::kNoValue,
		.component_id = {},
		.kind = nox::detail::EntityCommand::Kind::Create,
		.is_added = false });
	return entity;
}

void nox::EntityCommands::Delete(const nox::Entity entity)
{
	buffer_.commands.emplace_back(nox::detail::EntityCommand{
		.entity = entity,
		.value_offset = nox::detail::EntityCommand::kNoValue,
		.component_id = {},
		.kind = nox::detail::EntityCommand::Kind::Delete,
		.is_added = false });
}

void nox::EntityCommands::PushAddComponent(const nox::Entity entity, const nox::ComponentId component_id, const std::span<const std::byte> value)
{
	nox::uint32 value_offset = nox::detail::EntityCommand::kNoValue;
	if (value.empty() == false)
	{
		value_offset = static_cast<nox::uint32>(buffer_.values.size());
		buffer_.values.append_range(value);
	}

	buffer_.commands.emplace_back(nox::detail::EntityCommand{
		.entity = entity,
		.value_offset = value_offset,
		.component_id = component_id,
		.kind = nox::detail::EntityCommand::Kind::AddComponent,
		.is_added = false });
}

void nox::EntityCommands::PushRemoveComponent(const nox::Entity entity, const nox::ComponentId component_id)
{
	buffer_.commands.emplace_back(nox::detail::EntityCommand{
		.entity = entity,
		.value_offset = nox::detail::EntityCommand::kNoValue,
		.component_id = component_id,
		.kind = nox::detail::EntityCommand::Kind::RemoveComponent,
		.is_added = false });
}
