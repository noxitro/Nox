//	Copyright (c) 2023-2026 noxitro
//	SPDX-License-Identifier: MIT

///	@file	updater_node.h
///	@brief	UpdaterGraphのノード記述(System/Logic/Service共通)
#pragma once

namespace nox
{
	class World;
}

namespace nox::detail
{
	struct UpdaterNodeOwnerBase {};

	class ServiceBase;

	/// @brief 参照・ポインタ・constを外した、引数の中身の型
	template<class Arg>
	using argument_value_t = std::remove_const_t<std::remove_pointer_t<std::remove_reference_t<Arg>>>;

	/// @brief Serviceを受け取る引数か (参照なら必須、ポインタなら無いときにnullptrを渡す)
	template<class Arg>
	inline constexpr bool is_service_argument_v =
		(std::is_lvalue_reference_v<Arg> || std::is_pointer_v<Arg>) &&
		std::derived_from<nox::detail::argument_value_t<Arg>, nox::detail::ServiceBase>;
}

namespace nox
{
	/// @brief 必要なコンポーネントを指定
	/// @tparam ...Types 
	template<class... Types> //requires ( (std::is_base_of_v<nox::detail::IComponentData, Types> &&  std::is_same_v<nox::detail::IComponentData, Types> == false && ...))
	struct RequireComponents final {};

	/// @brief 除外するコンポーネントを指定
	/// @tparam ...Types 
	template<class... Types> //requires ( (std::is_base_of_v<nox::detail::IComponentData, Types> &&  std::is_same_v<nox::detail::IComponentData, Types> == false && ...))
	struct ExcludeComponents final {};

	/// @brief このシステムの前に実行されるシステムを指定
	/// @tparam ...Types 
	template<class... Types> //requires ( (std::is_base_of_v<nox::detail::UpdaterNodeOwnerBase, Types> &&  std::is_same_v<nox::detail::UpdaterNodeOwnerBase, Types> == false && ...))
	struct RunAfter final {};

	/// @brief このシステムの後に実行されるシステムを指定
	/// @tparam ...Types 
	template<class... Types> //requires ( (std::is_base_of_v<nox::detail::UpdaterNodeOwnerBase, Types> &&  std::is_same_v<nox::detail::UpdaterNodeOwnerBase, Types> == false && ...))
	struct RunBefore final {};

	namespace detail
	{
		template<class>
		struct is_require_components : std::false_type {};

		template<class... Types>
		struct is_require_components<nox::RequireComponents<Types...>> : std::true_type {};

		template<class>
		struct is_exclude_components : std::false_type {};

		template<class... Types>
		struct is_exclude_components<nox::ExcludeComponents<Types...>> : std::true_type {};

		template<class>
		struct is_run_after : std::false_type {};

		template<class... Types>
		struct is_run_after<nox::RunAfter<Types...>> : std::true_type {};

		template<class>
		struct is_run_before : std::false_type {};

		template<class... Types>
		struct is_run_before<nox::RunBefore<Types...>> : std::true_type {};

		template<class T>
		constexpr static bool is_require_components_v = nox::detail::is_require_components<T>::value;

		template<class T>
		constexpr static bool is_exclude_components_v = nox::detail::is_exclude_components<T>::value;

		template<class T>
		constexpr static bool is_run_after_v = nox::detail::is_run_after<T>::value;

		template<class T>
		constexpr static bool is_run_before_v = nox::detail::is_run_before<T>::value;
	}

}


namespace nox::detail::updater_graph
{
	enum class NodeTrigger : nox::uint8
	{
		/// @brief 毎フレーム実行
		Update,
		Add,
		Remove,
		Init,
		Terminate,
	};

	enum class OrderKind : nox::uint8
	{
		Before,
		After,
	};

	/// @brief 引数またはthisの情報
	struct NodeAccess final
	{
		enum class AccessSource : nox::uint8 {
			Self,
			Service,
			Component,
			/// @brief World全体。Editorとの橋渡しのように、Worldを丸ごと触る処理だけが使う
			World,
		};

		/// @brief 修飾のない型情報。Worldならnullptr
		const nox::reflection::Type* type;
		/// @brief 非constの書き込み可能
		bool is_write : 1;
		/// @brief 引数がオプションかどうか。オプションの場合、引数が存在しない場合はnullptrが渡される
		bool is_optional : 1;
		AccessSource source : 2;
	};

	/// @brief RunAfter/RunBeforeの情報
	struct NodeOrder final
	{
		const nox::reflection::Type* type;
		nox::detail::updater_graph::OrderKind kind;
		std::string_view method_name;
	};

	/// @brief フ	レームで揮発されるノードの実行コンテキスト情報
	/// @details	ECB(EntityCommandBuffer)など
	struct NodeFrameContext final
	{

	};

	/// @brief 実行メソッド情報
	struct NodeMethod final
	{
		std::string_view method_name;
		void(*invoke)(void* owner, void* const* args, nox::detail::updater_graph::NodeFrameContext& frame);

		nox::detail::updater_graph::NodeTrigger trigger;

		/// @brief 引数の情報。invokeのargsと同じ並び
		std::span<const nox::detail::updater_graph::NodeAccess> accesses;
	};

	/// @brief 
	/// @tparam ...Options runafterなど
	/// @tparam Phase 関数、フェーズ
	template<auto Phase, nox::detail::updater_graph::NodeTrigger trigger, class... Options>
	struct Register final {};
}
