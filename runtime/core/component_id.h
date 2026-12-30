//	Copyright (c) 2023-2026 noxitro
//	SPDX-License-Identifier: MIT

///	@file	component_id.h
///	@brief	component_id
#pragma once

namespace nox
{
	enum class ComponentId : nox::uint16 {};
}

namespace nox::detail
{
	constexpr nox::uint16 kMaxComponentTypeCount = std::numeric_limits<nox::uint16>::max();

	const nox::reflection::Type& GetComponentType(const nox::ComponentId id)noexcept;
	nox::ComponentId GetComponentId(const nox::reflection::Type& type)noexcept;
	nox::ComponentId AssignComponentId(const nox::reflection::Type& type)noexcept;

	struct IComponentData;
	class EntityLogicBase;

	/// @brief entityに付けられる型 (ComponentとEntityLogic) のidを取得する。Archetypeの列として持てない型はコンパイルエラーになる
	template<class T>
	inline nox::ComponentId GetComponentId()noexcept
	{
		static_assert(std::derived_from<T, nox::detail::IComponentData> || std::derived_from<T, nox::detail::EntityLogicBase>, "entityに付けられるのは、ComponentとEntityLogicだけです");
		static_assert(std::is_trivially_copyable_v<T> && std::is_trivially_destructible_v<T>, "entityに付ける型は、trivially copyableかつtrivially destructibleである必要があります");
		static_assert(alignof(T) <= 16, "entityに付ける型のアラインメントは16byte以下である必要があります");

		static const nox::ComponentId id = nox::detail::GetComponentId(nox::reflection::Typeof<T>());
		return id;
	}
}
