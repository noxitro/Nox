//	Copyright (c) 2023-2026 noxitro
//	SPDX-License-Identifier: MIT

///	@file	node_descriptor.h
///	@brief	node_descriptor
#pragma once
#include	"updater_node.h"

namespace nox::detail::updater_graph
{
	/// @brief Serviceのメソッドを、型を消して呼び出すための情報
	template<class T, auto function, class ArgsTuple>
	struct ServiceMethodTraits;

	template<class T, auto function, class... Args>
	struct ServiceMethodTraits<T, function, std::tuple<Args...>> final
	{
	private:
		static_assert(((nox::detail::is_service_argument_v<Args> || std::same_as<Args, nox::World&>) && ...),
			"Serviceのメソッドの引数に書けるのは、Serviceの参照かポインタ、nox::World&だけです");
		static_assert(std::is_void_v<nox::function_result_t<decltype(function)>>, "Serviceのメソッドの戻り値はvoidです");

		template<class Arg>
		static consteval nox::detail::updater_graph::NodeAccess MakeAccess()noexcept
		{
			if constexpr (std::same_as<Arg, nox::World&>)
			{
				return { .type = nullptr, .is_write = true, .is_optional = false, .source = nox::detail::updater_graph::NodeAccess::AccessSource::World };
			}
			else
			{
				return {
					.type = &nox::reflection::Typeof<nox::detail::argument_value_t<Arg>>(),
					.is_write = std::is_const_v<std::remove_pointer_t<std::remove_reference_t<Arg>>> == false,
					.is_optional = std::is_pointer_v<Arg>,
					.source = nox::detail::updater_graph::NodeAccess::AccessSource::Service };
			}
		}

		template<class Arg>
		static inline Arg ToArgument(void* const value)noexcept
		{
			if constexpr (std::same_as<Arg, nox::World&>)
			{
				return *static_cast<nox::World*>(value);
			}
			else
			{
				auto* const service = static_cast<nox::detail::argument_value_t<Arg>*>(static_cast<nox::detail::ServiceBase*>(value));
				if constexpr (std::is_pointer_v<Arg>)
				{
					return service;
				}
				else
				{
					return *service;
				}
			}
		}

	public:
		static constexpr std::array<nox::detail::updater_graph::NodeAccess, sizeof...(Args)> accesses{ MakeAccess<Args>()... };

		/// @param owner メソッドを持つService (ServiceBase*)
		/// @param args 引数の実体。ServiceはServiceBase*、WorldはWorld*
		static void Invoke(void* const owner, [[maybe_unused]] void* const* const args, nox::detail::updater_graph::NodeFrameContext&)
		{
			[owner, args]<std::size_t... Indices>(std::index_sequence<Indices...>)
			{
				(static_cast<T*>(static_cast<nox::detail::ServiceBase*>(owner))->*function)(ToArgument<Args>(args[Indices])...);
			}(std::index_sequence_for<Args...>{});
		}
	};

	template<class T, class... RegisterList>
	struct RegisterTraits;

	template<class T, auto function, nox::detail::updater_graph::NodeTrigger trigger, class... Options>
	struct RegisterTraits<T, nox::detail::updater_graph::Register<function, trigger, Options...>> final
	{
	private:
		constexpr RegisterTraits() = delete;
		constexpr RegisterTraits(const RegisterTraits&) = delete;
		constexpr RegisterTraits(RegisterTraits&&) = delete;

		static consteval nox::detail::updater_graph::NodeMethod MakeMethod()noexcept
		{
			if constexpr (std::is_base_of_v<nox::detail::ServiceBase, T>)
			{
				using Traits = nox::detail::updater_graph::ServiceMethodTraits<T, function, nox::function_args_tuple_t<decltype(function)>>;
				return {
					.method_name = nox::util::NameofValue<function>(),
					.invoke = &Traits::Invoke,
					.trigger = trigger,
					.accesses = Traits::accesses
				};
			}
			else
			{
				//	TODO: System / Logic の実行は未実装
				return {
					.method_name = nox::util::NameofValue<function>(),
					.invoke = nullptr,
					.trigger = trigger,
					.accesses = {}
				};
			}
		}

	public:
		static constexpr nox::detail::updater_graph::NodeMethod value = MakeMethod();
	};
}

namespace nox
{
	struct NodeDescriptor final
	{
		/// @brief system/logic/serviceの型情報
		const nox::reflection::Type* type;
		std::span<const nox::detail::updater_graph::NodeMethod> methods;
	};

	namespace detail
	{
		template<class T, class List>
		struct NodeDescriptorBuilder;

		template<class T, class... Registers>
		struct NodeDescriptorBuilder<T, std::tuple<Registers...>> final
		{
		private:
			static constexpr std::array<nox::detail::updater_graph::NodeMethod, sizeof...(Registers)> methods
			{ nox::detail::updater_graph::RegisterTraits<T, Registers>::value... };
		public:
			static constexpr nox::NodeDescriptor value{
				.type = &nox::reflection::Typeof<T>(),
				.methods = methods
			};
		};
	}

	template<class T, class... Registers>
	constexpr const nox::NodeDescriptor& node_descriptor_v = nox::detail::NodeDescriptorBuilder<T, std::tuple<Registers...>>::value;
}