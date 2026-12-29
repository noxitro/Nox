//	Copyright (c) 2023-2026 noxitro
//	SPDX-License-Identifier: MIT

///	@file	updater_node.h
///	@brief	UpdaterGraphのノード記述(System/Logic/Service共通)
#pragma once

namespace nox
{
	class World;
	class EntityCommands;
}

namespace nox::detail
{
	/// @brief UpdaterGraphのノードを持つ型 (EntitySystem / EntityLogic / Service) の共通の印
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

namespace nox::concepts
{
	/// @brief RunAfter / RunBefore の相手に書ける型か
	template<class T>
	concept OrderTarget = std::derived_from<T, nox::detail::UpdaterNodeOwnerBase>;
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

	/// @brief 指定した型 (EntitySystem / EntityLogic / Service) の後に実行する
	/// @tparam ...Types 
	template<class... Types> //requires ( (std::is_base_of_v<nox::detail::UpdaterNodeOwnerBase, Types> &&  std::is_same_v<nox::detail::UpdaterNodeOwnerBase, Types> == false && ...))
	struct RunAfter final {};

	/// @brief 指定した型 (EntitySystem / EntityLogic / Service) の前に実行する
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

		/// @brief オプションとして書ける型か
		template<class T>
		constexpr static bool is_node_option_v =
			nox::detail::is_require_components_v<T> ||
			nox::detail::is_exclude_components_v<T> ||
			nox::detail::is_run_after_v<T> ||
			nox::detail::is_run_before_v<T>;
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
			/// @brief 処理中のentity自身
			Entity,
			/// @brief 構造変更のバッファ
			Commands,
			/// @brief 他のentityのComponentの読み取り
			Lookup,
			/// @brief 引数に書けない型
			Invalid,
		};

		/// @brief 修飾のない型情報。型で区別しないもの (World / Entity / Commands) ならnullptr
		const nox::reflection::Type* type;
		/// @brief 非constの書き込み可能
		bool is_write : 1;
		/// @brief 引数がオプションかどうか。オプションの場合、引数が存在しない場合はnullptrが渡される
		bool is_optional : 1;
		AccessSource source : 3;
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
		/// @brief 続けて処理する行数。Serviceのメソッドでは使わない
		nox::uint32 row_count;
		/// @brief このノード専用の構造変更のバッファ。引数で受け取らないノードならnullptr
		nox::EntityCommands* commands;
	};

	/// @brief メソッドを持つ型の種類
	enum class NodeOwnerKind : nox::uint8
	{
		Service,
		EntitySystem,
		EntityLogic,
	};

	/// @brief 実行メソッド情報
	struct NodeMethod final
	{
		std::string_view method_name;
		/// @brief		メソッドを呼ぶ関数
		/// @details	EntitySystem / EntityLogicでは、同じChunkの中で続くframe.row_count行をまとめて処理する。
		///				ownerと、argsのうち行ごとに変わるもの (Component / Entity) は、先頭の行を指す
		void(*invoke)(void* owner, void* const* args, nox::detail::updater_graph::NodeFrameContext& frame);

		nox::detail::updater_graph::NodeTrigger trigger;

		/// @brief 引数の情報。invokeのargsと同じ並び。EntityLogicでは、最後にthis (Self) が付く
		std::span<const nox::detail::updater_graph::NodeAccess> accesses;

		/// @brief Queryの必須の型。Serviceのメソッドでは空
		std::span<const nox::reflection::Type* const> required_types;
		/// @brief Queryの除外の型。Serviceのメソッドでは空
		std::span<const nox::reflection::Type* const> excluded_types;
		/// @brief RunAfter / RunBefore
		std::span<const nox::detail::updater_graph::NodeOrder> orders;
	};

	/// @brief Archetypeの1列。空の型はsizeが0で、どの行も同じ場所を指す
	struct ArchetypeColumn final
	{
		/// @brief Chunkの先頭からのオフセット
		nox::uint32 offset;
		nox::uint32 size;
	};

	/// @brief Archetypeが持つ行。Chunkの先頭にはnox::Entityが並ぶ
	struct ArchetypeRows final
	{
		std::byte* const* chunks;
		nox::uint32 row_count;
		nox::uint32 chunk_capacity;
	};

	/// @brief		どのQueryに入っているか
	/// @details	必須の型をkeptのArchetypeが全て持ち、除外の型をtouchedのArchetypeが1つも持たないQueryに入っている
	struct QueryMembership final
	{
		/// @brief どのQueryにも入っていない
		static constexpr nox::uint32 kNone = std::numeric_limits<nox::uint32>::max();

		nox::uint32 kept_archetype_index;
		nox::uint32 touched_archetype_index;

		inline constexpr bool operator==(const QueryMembership&)const noexcept = default;
	};

	/// @brief 入っているQueryが変わる行。同じChunkの中で続く行をまとめたもの
	struct EntityTransition final
	{
		nox::uint32 archetype_index;
		nox::uint32 row;
		nox::uint32 row_count;
		nox::detail::updater_graph::QueryMembership before;
		nox::detail::updater_graph::QueryMembership after;
	};

	/// @brief 
	/// @tparam ...Options runafterなど
	/// @tparam Phase 関数、フェーズ
	template<auto Phase, nox::detail::updater_graph::NodeTrigger trigger, class... Options>
	struct Register final {};
}
