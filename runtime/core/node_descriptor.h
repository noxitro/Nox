//	Copyright (c) 2023-2026 noxitro
//	SPDX-License-Identifier: MIT

///	@file	node_descriptor.h
///	@brief	node_descriptor
#pragma once
#include	"updater_node.h"
#include	"entity.h"
#include	"component.h"
#include	"ecs_definitions.h"

namespace nox
{
	template<class T>
	class ComponentLookup;
}

namespace nox::detail
{
	class EntityLogicBase;

	/// @brief EntitySystemが定義していないメソッドの印。基底が、この型を取る同じ名前のメソッドを宣言しておく
	struct UndefinedEcsMethod;

	struct EcsAccess final
	{
		/// @brief 基底のテンプレート引数に並べたオプション
		template<class T>
		using OptionList = typename T::OptionList;

		//	下の3つは、EntitySystemのメソッドを返す。定義していなければnullptr。
		//	派生クラスが同じ名前を宣言すると基底の印は隠れるので、アドレスを取れないのは、
		//	オーバーロードしているか、privateなのにfriendになっていないときだけになる

		template<class T>
		static consteval auto GetOnUpdate()noexcept
		{
			if constexpr (requires { &T::OnUpdate; })
			{
				return ToDefinedMethod(&T::OnUpdate);
			}
			else
			{
				static_assert(false, "OnUpdateを登録できません。同じ名前のオーバーロードを書いているか、privateなのに NOX_ECS_DECLARE_VERIFY を書いていません");
				return nullptr;
			}
		}

		template<class T>
		static consteval auto GetOnAdd()noexcept
		{
			if constexpr (requires { &T::OnAdd; })
			{
				return ToDefinedMethod(&T::OnAdd);
			}
			else
			{
				static_assert(false, "OnAddを登録できません。同じ名前のオーバーロードを書いているか、privateなのに NOX_ECS_DECLARE_VERIFY を書いていません");
				return nullptr;
			}
		}

		template<class T>
		static consteval auto GetOnRemove()noexcept
		{
			if constexpr (requires { &T::OnRemove; })
			{
				return ToDefinedMethod(&T::OnRemove);
			}
			else
			{
				static_assert(false, "OnRemoveを登録できません。同じ名前のオーバーロードを書いているか、privateなのに NOX_ECS_DECLARE_VERIFY を書いていません");
				return nullptr;
			}
		}

	private:
		template<class Method>
		static consteval auto ToDefinedMethod(const Method method)noexcept
		{
			if constexpr (std::is_same_v<Method, void(*)(nox::detail::UndefinedEcsMethod&)>)
			{
				return nullptr;
			}
			else
			{
				return method;
			}
		}
	};
}

namespace nox::detail::updater_graph
{
	/// @brief 1つのメソッドが受け取れる引数の上限 (EntityLogicのthisを含む)
	inline constexpr std::size_t kMaxNodeAccessCount = 16u;

#pragma region 型の並び
	//	std::tupleは型を並べる印としてだけ使い、実体は作らない (前方宣言だけの型も並べられるように)

	template<class... Lists>
	struct concat_list;

	template<>
	struct concat_list<> { using type = std::tuple<>; };

	template<class... Types>
	struct concat_list<std::tuple<Types...>> { using type = std::tuple<Types...>; };

	template<class... Lhs, class... Rhs, class... Rest>
	struct concat_list<std::tuple<Lhs...>, std::tuple<Rhs...>, Rest...> : concat_list<std::tuple<Lhs..., Rhs...>, Rest...> {};

	template<class... Lists>
	using concat_list_t = typename nox::detail::updater_graph::concat_list<Lists...>::type;

	template<class T, class List>
	inline constexpr bool is_in_list_v = false;

	template<class T, class... Types>
	inline constexpr bool is_in_list_v<T, std::tuple<Types...>> = (std::is_same_v<T, Types> || ...);

	/// @brief オプション1つから、指定した種類の中身を取り出す。種類が違えば空
	template<template<class...> class Kind, class Option>
	struct option_types { using type = std::tuple<>; };

	template<template<class...> class Kind, class... Types>
	struct option_types<Kind, Kind<Types...>> { using type = std::tuple<Types...>; };

	/// @brief オプションの並びから、指定した種類の中身を全てつないで取り出す
	template<template<class...> class Kind, class OptionList>
	struct collect_options;

	template<template<class...> class Kind, class... Options>
	struct collect_options<Kind, std::tuple<Options...>> : concat_list<typename nox::detail::updater_graph::option_types<Kind, Options>::type...> {};

	template<template<class...> class Kind, class OptionList>
	using collect_options_t = typename nox::detail::updater_graph::collect_options<Kind, OptionList>::type;
#pragma endregion

#pragma region 引数
	template<class>
	struct is_component_lookup : std::false_type {};

	template<class T>
	struct is_component_lookup<nox::ComponentLookup<T>> : std::true_type {};

	/// @brief 引数の型から、何を受け取る引数かを決める
	template<class Arg>
	[[nodiscard]] inline consteval nox::detail::updater_graph::NodeAccess::AccessSource GetAccessSource()noexcept
	{
		using Value = nox::detail::argument_value_t<Arg>;
		using AccessSource = nox::detail::updater_graph::NodeAccess::AccessSource;

		//	EntityCommandsとWorldは前方宣言だけのことがあるので、継承を調べる前に分ける
		if constexpr (std::is_same_v<Arg, nox::EntityCommands&>)
		{
			return AccessSource::Commands;
		}
		else if constexpr (std::is_same_v<Arg, nox::World&>)
		{
			return AccessSource::World;
		}
		else if constexpr (std::is_same_v<Value, nox::EntityCommands> || std::is_same_v<Value, nox::World>)
		{
			return AccessSource::Invalid;
		}
		else if constexpr (std::is_same_v<Arg, nox::Entity>)
		{
			return AccessSource::Entity;
		}
		else if constexpr (nox::detail::updater_graph::is_component_lookup<Arg>::value)
		{
			return AccessSource::Lookup;
		}
		else if constexpr (std::is_class_v<Value> == false)
		{
			return AccessSource::Invalid;
		}
		else if constexpr (nox::detail::is_service_argument_v<Arg>)
		{
			return AccessSource::Service;
		}
		else if constexpr (std::is_lvalue_reference_v<Arg> && nox::concepts::Component<Value>)
		{
			return AccessSource::Component;
		}
		else
		{
			return AccessSource::Invalid;
		}
	}

	/// @brief メソッドの名前。所属する型や引数の綴りはコンパイラで違うので、名前だけを取り出す
	template<auto function>
	[[nodiscard]] inline consteval std::string_view GetMethodName()noexcept
	{
		constexpr std::string_view signature = nox::util::NameofValue<function>();
#if defined(__clang__) || defined(__GNUC__)
		//	... [V = &nox::Type::Method]
		constexpr std::string_view prefix = "V = ";
		constexpr char terminator = ']';
#else
		//	... GetValueName<void __cdecl nox::Type::Method(int)>(void) noexcept
		constexpr std::string_view prefix = "GetValueName<";
		constexpr char terminator = '(';
#endif
		static_assert(signature.contains(prefix), "コンパイラの関数シグネチャの形が変わっています");

		//	テンプレート引数の中の "::" と区切りは数えない
		std::size_t first = signature.find(prefix) + prefix.size();
		nox::int32 depth = 0;
		for (std::size_t i = first; i < signature.size(); ++i)
		{
			if (signature[i] == '<')
			{
				++depth;
			}
			else if (signature[i] == '>')
			{
				--depth;
			}
			else if (depth == 0 && signature[i] == terminator)
			{
				return signature.substr(first, i - first);
			}
			else if (depth == 0 && signature.substr(i).starts_with("::"))
			{
				first = i + 2u;
			}
		}
		return signature.substr(first);
	}

	template<class Arg>
	inline constexpr nox::detail::updater_graph::NodeAccess::AccessSource access_source_v = nox::detail::updater_graph::GetAccessSource<Arg>();

	template<class Arg>
	[[nodiscard]] inline consteval nox::detail::updater_graph::NodeAccess MakeAccess()noexcept
	{
		using AccessSource = nox::detail::updater_graph::NodeAccess::AccessSource;
		constexpr AccessSource source = nox::detail::updater_graph::access_source_v<Arg>;

		if constexpr (source == AccessSource::Lookup)
		{
			return { .type = &nox::reflection::Typeof<typename Arg::ComponentType>(), .is_write = false, .is_optional = false, .source = source };
		}
		else if constexpr (source == AccessSource::Service || source == AccessSource::Component)
		{
			return {
				.type = &nox::reflection::Typeof<nox::detail::argument_value_t<Arg>>(),
				.is_write = std::is_const_v<std::remove_pointer_t<std::remove_reference_t<Arg>>> == false,
				.is_optional = std::is_pointer_v<Arg>,
				.source = source };
		}
		else
		{
			return { .type = nullptr, .is_write = source == AccessSource::World, .is_optional = false, .source = source };
		}
	}

	/// @brief 型を消した引数の実体を、引数の型に戻す
	/// @param value ServiceはServiceBase*、World / ComponentLookupはWorld*、Component / Entityは先頭の行、EntityCommandsはEntityCommands*
	/// @param row 先頭の行から数えた行
	template<class Arg>
	[[nodiscard]] inline Arg ToArgument(void* const value, [[maybe_unused]] const nox::uint32 row)noexcept
	{
		using Value = nox::detail::argument_value_t<Arg>;
		using AccessSource = nox::detail::updater_graph::NodeAccess::AccessSource;
		constexpr AccessSource source = nox::detail::updater_graph::access_source_v<Arg>;

		if constexpr (source == AccessSource::World || source == AccessSource::Commands)
		{
			return *static_cast<Value*>(value);
		}
		else if constexpr (source == AccessSource::Lookup)
		{
			return Arg(*static_cast<const nox::World*>(value));
		}
		else if constexpr (source == AccessSource::Entity)
		{
			return static_cast<const nox::Entity*>(value)[row];
		}
		else if constexpr (source == AccessSource::Component)
		{
			//	空の型は列を持たないので、行を進めない
			return static_cast<Value*>(value)[std::is_empty_v<Value> ? 0u : row];
		}
		else
		{
			auto* const service = static_cast<Value*>(static_cast<nox::detail::ServiceBase*>(value));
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
#pragma endregion

#pragma region オプション
	/// @brief RunAfter / RunBefore の相手を確かめてから、辺の情報にする
	template<class T, class Target>
	[[nodiscard]] inline consteval nox::detail::updater_graph::NodeOrder MakeOrder(const nox::detail::updater_graph::OrderKind kind)noexcept
	{
		if constexpr (requires { sizeof(Target); } == false)
		{
			static_assert(false, "RunAfter / RunBefore の相手の定義が見えません。GetNodeDescriptor() の本体を書くファイル (EntitySystemなら登録するファイル) で、相手のヘッダを読んでください");
		}
		else
		{
			static_assert(nox::concepts::OrderTarget<Target>, "RunAfter / RunBefore の相手に書けるのは、EntitySystem / EntityLogic / Service だけです");
			static_assert(std::is_same_v<T, Target> == false, "RunAfter / RunBefore に自分自身は書けません");
			return { .type = &nox::reflection::Typeof<Target>(), .kind = kind, .method_name = {} };
		}
	}

	template<class T, class AfterList, class BeforeList>
	struct NodeOrderList;

	template<class T, class... Afters, class... Befores>
	struct NodeOrderList<T, std::tuple<Afters...>, std::tuple<Befores...>> final
	{
		static constexpr std::array<nox::detail::updater_graph::NodeOrder, sizeof...(Afters) + sizeof...(Befores)> value{
			nox::detail::updater_graph::MakeOrder<T, Afters>(nox::detail::updater_graph::OrderKind::After)...,
			nox::detail::updater_graph::MakeOrder<T, Befores>(nox::detail::updater_graph::OrderKind::Before)...
		};
	};

	/// @brief オプションの並びから、RunAfter / RunBefore を取り出したもの
	template<class T, class OptionList>
	inline constexpr std::span<const nox::detail::updater_graph::NodeOrder> node_orders_v = nox::detail::updater_graph::NodeOrderList<
		T,
		nox::detail::updater_graph::collect_options_t<nox::RunAfter, OptionList>,
		nox::detail::updater_graph::collect_options_t<nox::RunBefore, OptionList>>::value;

	template<class List>
	struct TypeInfoList;

	template<class... Types>
	struct TypeInfoList<std::tuple<Types...>> final
	{
		static constexpr std::array<const nox::reflection::Type*, sizeof...(Types)> value{ &nox::reflection::Typeof<Types>()... };
	};

	template<class List>
	inline constexpr bool is_component_list_v = false;

	template<class... Types>
	inline constexpr bool is_component_list_v<std::tuple<Types...>> = (nox::concepts::Component<Types> && ...);
#pragma endregion

	/// @brief Serviceのメソッドを、型を消して呼び出すための情報
	template<class T, auto function, class ArgsTuple>
	struct ServiceMethodTraits;

	template<class T, auto function, class... Args>
	struct ServiceMethodTraits<T, function, std::tuple<Args...>> final
	{
	private:
		using AccessSource = nox::detail::updater_graph::NodeAccess::AccessSource;

		static_assert(((nox::detail::updater_graph::access_source_v<Args> == AccessSource::Service || nox::detail::updater_graph::access_source_v<Args> == AccessSource::World) && ...),
			"Serviceのメソッドの引数に書けるのは、Serviceの参照かポインタ、nox::World&だけです");
		static_assert(std::is_void_v<nox::function_result_t<decltype(function)>>, "Serviceのメソッドの戻り値はvoidです");

	public:
		static constexpr std::array<nox::detail::updater_graph::NodeAccess, sizeof...(Args)> accesses{ nox::detail::updater_graph::MakeAccess<Args>()... };

		/// @param owner メソッドを持つService (ServiceBase*)
		static void Invoke(void* const owner, [[maybe_unused]] void* const* const args, nox::detail::updater_graph::NodeFrameContext&)
		{
			[owner, args]<std::size_t... Indices>(std::index_sequence<Indices...>)
			{
				(static_cast<T*>(static_cast<nox::detail::ServiceBase*>(owner))->*function)(nox::detail::updater_graph::ToArgument<Args>(args[Indices], 0u)...);
			}(std::index_sequence_for<Args...>{});
		}
	};

	/// @brief EntitySystem / EntityLogicのメソッドを、型を消して呼び出すための情報
	/// @tparam BaseOptionList 基底のテンプレート引数に書いたオプション
	/// @tparam RegisterOptionList Registerに書いたオプション
	template<class T, auto function, nox::detail::updater_graph::NodeTrigger trigger, class BaseOptionList, class RegisterOptionList, class ArgsTuple>
	struct EntityMethodTraits;

	template<class T, auto function, nox::detail::updater_graph::NodeTrigger trigger, class BaseOptionList, class RegisterOptionList, class... Args>
	struct EntityMethodTraits<T, function, trigger, BaseOptionList, RegisterOptionList, std::tuple<Args...>> final
	{
	private:
		using AccessSource = nox::detail::updater_graph::NodeAccess::AccessSource;
		using NodeTrigger = nox::detail::updater_graph::NodeTrigger;

		static constexpr bool kIsLogic = std::is_base_of_v<nox::detail::EntityLogicBase, T>;

		template<class Arg>
		static constexpr bool kIsValidArgument =
			nox::detail::updater_graph::access_source_v<Arg> != AccessSource::Invalid &&
			nox::detail::updater_graph::access_source_v<Arg> != AccessSource::World;

		static_assert((kIsValidArgument<Args> && ...),
			"EntitySystem / EntityLogicのメソッドの引数に書けるのは、Componentの参照、nox::Entity、Serviceの参照かポインタ、nox::EntityCommands&、nox::ComponentLookup<const T> だけです");
		static_assert(std::is_void_v<nox::function_result_t<decltype(function)>>, "EntitySystem / EntityLogicのメソッドの戻り値はvoidです");
		static_assert(kIsLogic || std::is_pointer_v<decltype(function)>, "EntitySystemのメソッドはstaticで書いてください");
		static_assert(trigger != NodeTrigger::Remove || ((nox::detail::updater_graph::access_source_v<Args> != AccessSource::Commands) && ...),
			"Queryから出るときに呼ばれるメソッドでは、nox::EntityCommands& を受け取れません");
		static_assert(sizeof...(Args) < nox::detail::updater_graph::kMaxNodeAccessCount, "メソッドの引数が多すぎます");

		/// @brief 引数で受け取るComponent
		using ArgumentComponents = nox::detail::updater_graph::concat_list_t<
			std::conditional_t<nox::detail::updater_graph::access_source_v<Args> == AccessSource::Component, std::tuple<nox::detail::argument_value_t<Args>>, std::tuple<>>...>;
		/// @brief nox::ComponentLookupで読むComponent
		template<class Arg>
		struct lookup_component { using type = std::tuple<>; };
		template<class U>
		struct lookup_component<nox::ComponentLookup<U>> { using type = std::tuple<std::remove_const_t<U>>; };

		template<class... LookupTypes>
		static consteval bool HasWriteConflict(std::type_identity<std::tuple<LookupTypes...>>)noexcept
		{
			return (nox::detail::updater_graph::is_in_list_v<LookupTypes&, std::tuple<Args...>> || ...);
		}
		static_assert(HasWriteConflict(std::type_identity<nox::detail::updater_graph::concat_list_t<typename lookup_component<Args>::type...>>{}) == false,
			"書き込むComponentと同じ型の nox::ComponentLookup は受け取れません");

		static_assert(kIsLogic || trigger != NodeTrigger::Update || std::tuple_size_v<ArgumentComponents> != 0u,
			"OnUpdateはComponentを1つ以上受け取る必要があります。1 tickに1回の処理はServiceのメソッドにしてください");

		using BaseRequired = nox::detail::updater_graph::collect_options_t<nox::RequireComponents, BaseOptionList>;
		using BaseExcluded = nox::detail::updater_graph::collect_options_t<nox::ExcludeComponents, BaseOptionList>;
		using RegisterRequired = nox::detail::updater_graph::collect_options_t<nox::RequireComponents, RegisterOptionList>;
		using RegisterExcluded = nox::detail::updater_graph::collect_options_t<nox::ExcludeComponents, RegisterOptionList>;
		static_assert(
			nox::detail::updater_graph::is_component_list_v<nox::detail::updater_graph::concat_list_t<BaseRequired, BaseExcluded, RegisterRequired, RegisterExcluded>>,
			"RequireComponents / ExcludeComponents に書けるのはComponentだけです");

		//	EntityLogicのAdd / Removeは、ロジックのQuery (ロジック自身と基底のオプション) に入ったとき・出るときに呼ぶ
		static constexpr bool kUsesLogicQuery = kIsLogic && trigger != NodeTrigger::Update;
		static_assert(kUsesLogicQuery == false || (std::tuple_size_v<RegisterRequired> + std::tuple_size_v<RegisterExcluded>) == 0u,
			"Trigger::Add / Trigger::Remove のRegisterには、RequireComponents / ExcludeComponents を書けません。基底のテンプレート引数に書いてください");
		static_assert(kUsesLogicQuery == false || ((nox::detail::updater_graph::access_source_v<Args> != AccessSource::Component || nox::detail::updater_graph::is_in_list_v<nox::detail::argument_value_t<Args>, BaseRequired>) && ...),
			"Trigger::Add / Trigger::Remove のメソッドが受け取るComponentは、基底のテンプレート引数の RequireComponents に書いてください");

		using RequiredList = nox::detail::updater_graph::concat_list_t<
			std::conditional_t<kIsLogic, std::tuple<T>, std::tuple<>>, BaseRequired, RegisterRequired, ArgumentComponents>;
		using ExcludedList = nox::detail::updater_graph::concat_list_t<BaseExcluded, RegisterExcluded>;

		static consteval auto MakeAccesses()noexcept
		{
			if constexpr (kIsLogic)
			{
				//	状態を持たないロジックは、衝突の原因にならない
				return std::array<nox::detail::updater_graph::NodeAccess, sizeof...(Args) + 1u>{
					nox::detail::updater_graph::MakeAccess<Args>()...,
					nox::detail::updater_graph::NodeAccess{
						.type = &nox::reflection::Typeof<T>(),
						.is_write = std::is_empty_v<T> == false && nox::is_function_const_v<decltype(function)> == false,
						.is_optional = false,
						.source = AccessSource::Self }
				};
			}
			else
			{
				return std::array<nox::detail::updater_graph::NodeAccess, sizeof...(Args)>{ nox::detail::updater_graph::MakeAccess<Args>()... };
			}
		}

	public:
		static constexpr auto accesses = MakeAccesses();
		static constexpr std::span<const nox::reflection::Type* const> required_types = nox::detail::updater_graph::TypeInfoList<RequiredList>::value;
		static constexpr std::span<const nox::reflection::Type* const> excluded_types = nox::detail::updater_graph::TypeInfoList<ExcludedList>::value;

		/// @param owner EntityLogicの先頭の行の状態。EntitySystemではnullptr
		static void Invoke([[maybe_unused]] void* const owner, [[maybe_unused]] void* const* const args, nox::detail::updater_graph::NodeFrameContext& frame)
		{
			//	引数の実体を値で受け取り直して、行ごとにargsを読み直さないようにする
			const auto invoke_rows = [owner, row_count = frame.row_count](auto* const... values)
				{
					for (nox::uint32 row = 0u; row < row_count; ++row)
					{
						if constexpr (kIsLogic)
						{
							T& self = static_cast<T*>(owner)[std::is_empty_v<T> ? 0u : row];
							(self.*function)(nox::detail::updater_graph::ToArgument<Args>(values, row)...);
						}
						else
						{
							function(nox::detail::updater_graph::ToArgument<Args>(values, row)...);
						}
					}
				};

			[&invoke_rows, args, &frame]<std::size_t... Indices>(std::index_sequence<Indices...>)
			{
				invoke_rows((nox::detail::updater_graph::access_source_v<Args> == AccessSource::Commands ? static_cast<void*>(frame.commands) : args[Indices])...);
			}(std::index_sequence_for<Args...>{});
		}
	};

	/// @brief Registerとして並べた型か
	template<class>
	inline constexpr bool is_register_v = false;

	template<auto function, nox::detail::updater_graph::NodeTrigger trigger, class... Options>
	inline constexpr bool is_register_v<nox::detail::updater_graph::Register<function, trigger, Options...>> = true;

	template<class T, class RegisterType>
	struct RegisterTraits;

	template<class T, auto function, nox::detail::updater_graph::NodeTrigger trigger, class... Options>
	struct RegisterTraits<T, nox::detail::updater_graph::Register<function, trigger, Options...>> final
	{
	private:
		constexpr RegisterTraits() = delete;
		constexpr RegisterTraits(const RegisterTraits&) = delete;
		constexpr RegisterTraits(RegisterTraits&&) = delete;

		static_assert((nox::detail::is_node_option_v<Options> && ...), "Registerのオプションに書けるのは、RequireComponents / ExcludeComponents / RunAfter / RunBefore だけです");

		static consteval nox::detail::updater_graph::NodeMethod MakeMethod()noexcept
		{
			using RegisterOptionList = std::tuple<Options...>;
			using ArgsTuple = nox::function_args_tuple_t<decltype(function)>;

			if constexpr (std::is_base_of_v<nox::detail::ServiceBase, T>)
			{
				static_assert(((nox::detail::is_run_after_v<Options> || nox::detail::is_run_before_v<Options>) && ...), "Serviceのメソッドに書けるオプションは、RunAfter / RunBefore だけです");
				static_assert(sizeof...(Options) == 0u || trigger == nox::detail::updater_graph::NodeTrigger::Update,
					"RunAfter / RunBefore を書けるのは、PhaseUpdateのメソッドだけです。InitとTerminateの順番は、引数で受け取るServiceから決まります");

				using Traits = nox::detail::updater_graph::ServiceMethodTraits<T, function, ArgsTuple>;
				return {
					.method_name = nox::detail::updater_graph::GetMethodName<function>(),
					.invoke = &Traits::Invoke,
					.trigger = trigger,
					.accesses = Traits::accesses,
					.required_types = {},
					.excluded_types = {},
					.orders = nox::detail::updater_graph::node_orders_v<T, RegisterOptionList>
				};
			}
			else
			{
				using BaseOptionList = nox::detail::EcsAccess::OptionList<T>;
				using Traits = nox::detail::updater_graph::EntityMethodTraits<T, function, trigger, BaseOptionList, RegisterOptionList, ArgsTuple>;
				return {
					.method_name = nox::detail::updater_graph::GetMethodName<function>(),
					.invoke = &Traits::Invoke,
					.trigger = trigger,
					.accesses = Traits::accesses,
					.required_types = Traits::required_types,
					.excluded_types = Traits::excluded_types,
					.orders = nox::detail::updater_graph::node_orders_v<T, nox::detail::updater_graph::concat_list_t<BaseOptionList, RegisterOptionList>>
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
		nox::detail::updater_graph::NodeOwnerKind owner_kind;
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
			static_assert((nox::detail::updater_graph::is_register_v<Registers> && ...), "node_descriptor_v<...> に並べられるのは、Register<...> だけです");

			static consteval nox::detail::updater_graph::NodeOwnerKind GetOwnerKind()noexcept
			{
				if constexpr (std::is_base_of_v<nox::detail::ServiceBase, T>)
				{
					return nox::detail::updater_graph::NodeOwnerKind::Service;
				}
				else if constexpr (std::is_base_of_v<nox::detail::EntityLogicBase, T>)
				{
					return nox::detail::updater_graph::NodeOwnerKind::EntityLogic;
				}
				else
				{
					return nox::detail::updater_graph::NodeOwnerKind::EntitySystem;
				}
			}

			static constexpr std::array<nox::detail::updater_graph::NodeMethod, sizeof...(Registers)> methods
			{ nox::detail::updater_graph::RegisterTraits<T, Registers>::value... };
		public:
			static constexpr nox::NodeDescriptor value{
				.type = &nox::reflection::Typeof<T>(),
				.owner_kind = GetOwnerKind(),
				.methods = methods
			};
		};
	}

	template<class T, class... Registers>
	constexpr const nox::NodeDescriptor& node_descriptor_v = nox::detail::NodeDescriptorBuilder<T, std::tuple<Registers...>>::value;
}
