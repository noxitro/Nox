//	Copyright (c) 2023-2026 noxitro
//	SPDX-License-Identifier: MIT

///	@file	component_lookup.h
///	@brief	component_lookup
#pragma once
#include	"entity.h"
#include	"component_id.h"

namespace nox
{
	class World;

	namespace detail
	{
		const void* FindComponent(const nox::World& world, nox::Entity entity, nox::ComponentId component_id)noexcept;
	}

	/// @brief		他のentityのComponentを読む窓口。EntitySystem / EntityLogicのメソッドに引数で渡される
	/// @details	読み取り専用。他のentityへ書き込むときはnox::EntityCommandsに積む
	/// @tparam T constを付けたComponentの型
	template<class T>
	class ComponentLookup final
	{
		static_assert(std::is_const_v<T>, "ComponentLookupは読み取り専用です。nox::ComponentLookup<const T> と書いてください");
	public:
		using ComponentType = std::remove_const_t<T>;

		inline explicit ComponentLookup(const nox::World& world)noexcept :
			world_(&world)
		{
		}

		/// @return entityが生きていないか、Componentを持っていなければnullptr
		[[nodiscard]] inline T* Find(const nox::Entity entity)const noexcept
		{
			return static_cast<T*>(nox::detail::FindComponent(*world_, entity, nox::detail::GetComponentId<ComponentType>()));
		}

	private:
		const nox::World* world_;
	};
}
