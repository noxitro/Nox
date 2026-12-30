//	Copyright (c) 2023-2026 noxitro
//	SPDX-License-Identifier: MIT

///	@file	entity_logic.h
///	@brief	entity_logic
#pragma once
#include	"entity.h"
#include	"node_descriptor.h"

namespace nox
{
	namespace detail
	{
		class EntityLogicBase : public nox::detail::UpdaterNodeOwnerBase
		{
		public:
			/// @brief メソッドの呼び出しフェーズ。EntityLogicの更新メソッドはこのいずれかで呼ばれる
			enum class Trigger : nox::uint8
			{
				Update,
				Add,
				Remove,
			};

		private:
			static inline consteval nox::detail::updater_graph::NodeTrigger ToNodeTrigger(Trigger trigger)noexcept
			{
				switch (trigger)
				{
				case Trigger::Update: return nox::detail::updater_graph::NodeTrigger::Update;
				case Trigger::Add: return nox::detail::updater_graph::NodeTrigger::Add;
				case Trigger::Remove: return nox::detail::updater_graph::NodeTrigger::Remove;
				default: return nox::detail::updater_graph::NodeTrigger::Update;
				}
			}

		protected:
			template<auto Method, nox::detail::EntityLogicBase::Trigger trigger, class... Options>
			using Register = nox::detail::updater_graph::Register<Method, ToNodeTrigger(trigger), Options...>;

			constexpr EntityLogicBase()noexcept = default;
		};
	}

	/// @brief		entityごとに状態 (メンバ変数) を持つ振る舞いの基底
	/// @details	entityへはComponentと同じく AddComponent<T>() で付ける。状態は0で埋まるので、初期値はTrigger::Addのメソッドで入れる。
	///				メソッドの名前は自由で、GetNodeDescriptor() が返す node_descriptor_v<...> に Register を並べて登録する。
	///				書き方の詳細は docs/runtime-ecs.md
	/// @tparam T 継承先の型
	/// @tparam ...Options 全てのメソッドに掛かるオプション。RequireComponents / ExcludeComponents / RunAfter / RunBefore を順番自由で並べる
	template<class T, class... Options>
	class EntityLogic : public nox::detail::EntityLogicBase
	{
		static_assert((nox::detail::is_node_option_v<Options> && ...), "EntityLogicのオプションに書けるのは、RequireComponents / ExcludeComponents / RunAfter / RunBefore だけです");

	private:
		friend struct ::nox::detail::EcsAccess;

		using OptionList = std::tuple<Options...>;

		/// @brief Registerに書いたメソッドを確かめる
		template<class RegisterType>
		struct RegisterVerifier final
		{
			static_assert(false, "node_descriptor_v<...> に並べられるのは、Register<...> だけです");

			template<class Other>
			static constexpr bool is_same_function_v = false;
		};

		template<auto function, nox::detail::updater_graph::NodeTrigger trigger, class... RegisterOptions>
		struct RegisterVerifier<nox::detail::updater_graph::Register<function, trigger, RegisterOptions...>> final
		{
			static_assert(std::is_member_function_pointer_v<decltype(function)>, "EntityLogicのメソッドは、staticでないメンバ関数で書いてください");
			static_assert(std::is_same_v<nox::function_class_t<decltype(function)>, T>, "Registerに書けるのは、自分のクラスのメンバ関数だけです");

			template<class Other>
			static constexpr bool is_same_function_v = false;

			template<auto other_function, nox::detail::updater_graph::NodeTrigger other_trigger, class... OtherOptions>
			static constexpr bool is_same_function_v<nox::detail::updater_graph::Register<other_function, other_trigger, OtherOptions...>> =
				std::is_same_v<std::integral_constant<decltype(function), function>, std::integral_constant<decltype(other_function), other_function>>;
		};

		template<class... Registers>
		static consteval const nox::NodeDescriptor& MakeNodeDescriptor()noexcept
		{
			static_assert(VerifyStorage());
			static_assert((IsRegisteredOnce<Registers, Registers...>() && ...), "同じメソッドを2回登録しています");
			return nox::detail::NodeDescriptorBuilder<T, std::tuple<Registers...>>::value;
		}

		template<class RegisterType, class... Registers>
		static consteval bool IsRegisteredOnce()noexcept
		{
			return (static_cast<std::size_t>(RegisterVerifier<RegisterType>::template is_same_function_v<Registers>) + ...) == 1u;
		}

		/// @brief 状態をArchetypeの列として持てるか
		static consteval bool VerifyStorage()noexcept
		{
			static_assert(std::is_final_v<T>, "EntityLogicはfinalである必要があります");
			static_assert(std::is_polymorphic_v<T> == false, "EntityLogicは仮想関数を持てません");
			static_assert(std::is_trivially_copyable_v<T> && std::is_trivially_destructible_v<T>, "EntityLogicのメンバ変数は、trivially copyableかつtrivially destructibleである必要があります");
			static_assert(std::is_trivially_default_constructible_v<T>, "EntityLogicのメンバ変数に初期値は書けません。状態は0で埋まるので、初期値はTrigger::Addのメソッドで入れてください");
			return true;
		}

	protected:
		constexpr EntityLogic()noexcept = default;

		template<class... Registers>
		static constexpr const nox::NodeDescriptor& node_descriptor_v = MakeNodeDescriptor<Registers...>();

		static consteval bool StaticDeclareVerify()noexcept
		{
			static_assert(VerifyStorage());
			static_assert(requires { T::GetNodeDescriptor(); }, "EntityLogicは、publicでstaticのGetNodeDescriptor()を定義する必要があります");
			return true;
		}
	};
}
