//	Copyright (c) 2023-2026 noxitro
//	SPDX-License-Identifier: MIT

///	@file	world_registery.h
///	@brief	world_registery
#pragma once
#include	"updater_node.h"
#include	"service_container.h"

namespace nox
{
	struct NodeDescriptor;
	/// @brief		NodeDescriptorの収集
	/// @details	EntitySytem, EntityLogic, Serviceの登録を行う。Serviceはここで生成する
	class WorldRegistery final
	{
	public:
		inline constexpr explicit WorldRegistery(nox::PmrVector<const nox::NodeDescriptor*>& node_descriptors, nox::ServiceContainer& service_container)noexcept
			: node_descriptors_(node_descriptors)
			, service_container_(service_container)
		{
		}

		template<class T> 
		inline void Register()
		{
			if constexpr (std::derived_from<T, nox::detail::ServiceBase>)
			{
				service_container_.Register<T>();
			}

			static_assert(nox::concepts::OrderTarget<T>, "登録できるのは、EntitySystem / EntityLogic / Service だけです");

			// GetNodeDescriptorを持っている
			if constexpr (requires { T::GetNodeDescriptor(); })
			{
				node_descriptors_.emplace_back(&T::GetNodeDescriptor());
			}
			else
			{
				static_assert(std::derived_from<T, nox::detail::ServiceBase>, "GetNodeDescriptor() をpublicに書いてください");
			}
		}

		template<class... Types> requires (sizeof...(Types) > 1)
		inline void Register()
		{
			(Register<Types>(), ...); 
		}
	private:
		

	private:
		nox::PmrVector<const nox::NodeDescriptor*>& node_descriptors_;
		nox::ServiceContainer& service_container_;
	};
}