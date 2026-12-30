// Copyright (c) 2023-2026 noxitro
// SPDX-License-Identifier: MIT

/// @file	entity_system.h
/// @brief	System
#pragma once
#include	"ecs_definitions.h"
#include	"node_descriptor.h"
#include	"entity.h"

namespace nox
{
	namespace detail
	{
		/// @brief		ECSのSystem
		///				OnUpdate,OnAdd,OnRemoveを提供する
		/// @details	インスタンス化は不可。
		struct EntitySystemBase : nox::detail::UpdaterNodeOwnerBase
		{
			constexpr EntitySystemBase()noexcept = delete;
			constexpr EntitySystemBase(const EntitySystemBase&)noexcept = delete;
			constexpr EntitySystemBase(EntitySystemBase&&)noexcept = delete;
		};
	}

	namespace concepts
	{
		/// @brief ECSのSystemか
		template<class T>
		concept EntitySystem = 
			std::is_same_v<T, nox::detail::EntitySystemBase> == false && 
			std::is_base_of_v<nox::detail::EntitySystemBase, T>;
	}

	/// @brief		Componentの揃ったentityをまとめて処理するSystemの基底
	/// @details	staticの OnUpdate (毎tick) / OnAdd (Queryに入ったとき) / OnRemove (Queryから出るとき) を、使うものだけ定義する。
	///				使うものは引数に並べる。引数のComponentとオプションから、対象のentity (Query) が決まる。
	///				書き方の詳細は docs/runtime-ecs.md
	/// @code
	///	class Movement final : public nox::EntitySystem<Movement, nox::RunAfter<Input>>
	///	{
	///		NOX_ECS_DECLARE_VERIFY(Movement);
	///	private:
	///		static void OnUpdate(nox::components::LocalPosition& position, const nox::components::Velocity& velocity);
	///	};
	/// @endcode
	/// @tparam T 継承先の型
	/// @tparam ...Options RequireComponents / ExcludeComponents / RunAfter / RunBefore を順番自由で並べる
	template<class T, class... Options>
	struct EntitySystem : public nox::detail::EntitySystemBase
	{
		static_assert((nox::detail::is_node_option_v<Options> && ...), "EntitySystemのオプションに書けるのは、RequireComponents / ExcludeComponents / RunAfter / RunBefore だけです");

	private:
		friend struct ::nox::detail::EcsAccess;

		using OptionList = std::tuple<Options...>;

		//	継承先が定義していないことを見分けるための印。継承先が同じ名前を宣言すると隠れる
		static void OnUpdate(nox::detail::UndefinedEcsMethod&);
		static void OnAdd(nox::detail::UndefinedEcsMethod&);
		static void OnRemove(nox::detail::UndefinedEcsMethod&);

		/// @brief 定義していないメソッド (nullptr) なら空にする
		template<auto function, nox::detail::updater_graph::NodeTrigger trigger>
		using RegisterIfDefined = std::conditional_t<
			std::is_null_pointer_v<std::remove_const_t<decltype(function)>>,
			std::tuple<>,
			std::tuple<nox::detail::updater_graph::Register<function, trigger>>>;

		template<class U>
		using RegisterList = nox::detail::updater_graph::concat_list_t<
			RegisterIfDefined<nox::detail::EcsAccess::GetOnUpdate<U>(), nox::detail::updater_graph::NodeTrigger::Update>,
			RegisterIfDefined<nox::detail::EcsAccess::GetOnAdd<U>(), nox::detail::updater_graph::NodeTrigger::Add>,
			RegisterIfDefined<nox::detail::EcsAccess::GetOnRemove<U>(), nox::detail::updater_graph::NodeTrigger::Remove>>;

	protected:
		static consteval bool StaticDeclareVerify()noexcept
		{
			static_assert(std::tuple_size_v<RegisterList<T>> != 0u, "EntitySystemは OnUpdate / OnAdd / OnRemove のどれかを定義する必要があります");
			return true;
		}
	public:
		static constexpr const nox::NodeDescriptor& GetNodeDescriptor()noexcept
		{
			static_assert(StaticDeclareVerify());
			return nox::detail::NodeDescriptorBuilder<T, RegisterList<T>>::value;
		}
	};
}
