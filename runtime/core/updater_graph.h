//	Copyright (c) 2023-2026 noxitro
//	SPDX-License-Identifier: MIT

///	@file	updater_graph.h
///	@brief	updater_graph
#pragma once
#include	"entity_commands.h"
#include	"updater_node.h"

namespace nox
{
	struct NodeDescriptor;
	class ServiceContainer;
	class World;

	/// @brief		実行
	/// @details	Add()で集めた記述子から、Build()で段階ごとの実行順を1度だけ組む。毎フレームは、組んだ配列を順に呼ぶだけ
	class UpdaterGraph final
	{
	public:
		/// @brief 実行の段階。1 tickの中では Add → Update → Remove の順に進む
		enum class Stage : nox::uint8
		{
			Init,
			/// @brief Queryに入ったentityへの処理
			Add,
			/// @brief 毎tickの処理
			Update,
			/// @brief Queryから出るentityへの処理
			Remove,
			Terminate,
			_Max
		};

#if NOX_DEVELOP
		/// @brief Editorなどへ見せるための、実行順のグラフ
		struct OrderGraph final
		{
			struct Node final
			{
				const nox::reflection::Type* type;
				std::string_view method_name;
				nox::UpdaterGraph::Stage stage;
				/// @brief 先に実行するものをたどった深さ。段階をまたいで増えていくので、そのまま表示の列に使える
				nox::uint32 layer;
			};

			/// @brief nodesの位置で表した前後の関係。fromを先に実行する
			struct Edge final
			{
				nox::uint32 from;
				nox::uint32 to;
			};

			/// @brief 実行する順のノード
			nox::Vector<Node> nodes;
			nox::Vector<Edge> edges;
		};
#endif // NOX_DEVELOP

		/// @brief ノードの記述子を足す。Build()より前に呼ぶこと
		void Add(std::span<const nox::NodeDescriptor* const> node_descriptors);

		/// @brief		実行順を組み、各ノードへ渡す引数を引いておく
		/// @details	順番は登録順に左右されない。
		///				- Init					: 引数に受け取るServiceを先に初期化する。決まらない所は型名の順
		///				- Add / Update / Remove	: RunAfter / RunBefore の順。決まらない所は型名の順、同じ型の中はメソッド名の順
		///				- Terminate				: Initの逆順
		/// @return 順番を決められないか、RunAfter / RunBefore の相手が見つからなければfalse。理由はログに残す
		[[nodiscard]] bool Build(nox::World& world, const nox::ServiceContainer& service_container);

		/// @brief Init / Update / Terminate のノードを順に実行する
		void Execute(Stage stage);
		/// @brief Add / Remove のノードを、Queryに入る・出る行について順に実行する
		void Execute(Stage stage, std::span<const nox::detail::updater_graph::EntityTransition> transitions);

		[[nodiscard]] inline bool HasNodes(const Stage stage)const noexcept
		{
			return nodes_[static_cast<std::size_t>(stage)].empty() == false;
		}

		/// @brief 構造変更を積むノードのバッファ。ノードの実行順に並ぶ
		[[nodiscard]] inline std::span<nox::detail::EntityCommandBuffer> GetCommandBuffers()noexcept
		{
			return command_buffers_;
		}

#if NOX_DEVELOP
		/// @brief		今の実行順を、宣言された前後の関係と一緒に返す
		/// @details	呼ばれたときに組み立てる。毎フレーム呼ばないこと
		/// @param service_container Build() に渡したもの
		[[nodiscard]] OrderGraph CollectOrderGraph(const nox::ServiceContainer& service_container)const;
#endif // NOX_DEVELOP

	private:
		static constexpr nox::uint32 kInvalidIndex = std::numeric_limits<nox::uint32>::max();

		struct Node final
		{
			void(*invoke)(void* owner, void* const* args, nox::detail::updater_graph::NodeFrameContext& frame);
			/// @brief Serviceの実体。EntitySystem / EntityLogicではnullptr
			void* owner;
			/// @brief 引数の実体。行ごとに変わる引数はnullptrにしておき、実行のときに埋める
			void* const* args;
			/// @brief entity_queries_の位置。ServiceのノードならkInvalidIndex
			nox::uint32 entity_query_index;
			/// @brief command_buffers_の位置。構造変更を積まないノードならkInvalidIndex
			nox::uint32 command_buffer_index;
		};

		/// @brief Queryから見た1つのArchetype
		struct QueryArchetype final
		{
			nox::uint32 archetype_index;
			/// @brief EntityQuery::columnsの位置
			nox::uint32 column_offset;
			/// @brief 必須の型を全て持っているか
			bool has_required;
			/// @brief 除外の型をどれか持っているか
			bool has_excluded;
		};

		/// @brief EntitySystem / EntityLogicのノード1つの対象
		struct EntityQuery final
		{
			const nox::detail::updater_graph::NodeMethod* method;
			nox::Vector<nox::ComponentId> required_ids;
			nox::Vector<nox::ComponentId> excluded_ids;
			/// @brief 行ごとに変わる引数の番号
			nox::Vector<nox::uint32> row_args;

			/// @brief Updateのノードでは一致するArchetypeだけ、Add / Removeのノードでは全てのArchetypeを番号順に持つ
			nox::Vector<QueryArchetype> archetypes;
			/// @brief 一致するArchetypeごとに、row_argsと同じ並びの列
			nox::Vector<nox::detail::updater_graph::ArchetypeColumn> columns;

			[[nodiscard]] inline bool Contains(const nox::detail::updater_graph::QueryMembership& membership)const noexcept
			{
				return membership.kept_archetype_index != nox::detail::updater_graph::QueryMembership::kNone &&
					archetypes[membership.kept_archetype_index].has_required &&
					archetypes[membership.touched_archetype_index].has_excluded == false;
			}
		};

		/// @brief 実行順を決めている途中のメソッド
		struct OrderedMethod final
		{
			const nox::NodeDescriptor* node_descriptor;
			const nox::detail::updater_graph::NodeMethod* method;
		};

		/// @brief beforeがafterより先に実行するものとして、RunAfter / RunBefore で宣言されているか
		[[nodiscard]] static bool IsOrdered(const OrderedMethod& before, const OrderedMethod& after, const nox::ServiceContainer& service_container);

		/// @brief 記述子を、Serviceを初期化する順に並べ替える
		[[nodiscard]] bool SortByInitOrder(const nox::ServiceContainer& service_container);
		/// @brief RunAfter / RunBefore の相手がいるかを確かめる
		[[nodiscard]] bool VerifyOrders(const nox::ServiceContainer& service_container)const;
		/// @brief 1つの段階のメソッドを、RunAfter / RunBefore の順に並べる。node_descriptors_は型名の順に並んでいること
		[[nodiscard]] bool CollectOrderedMethods(nox::detail::updater_graph::NodeTrigger trigger, const nox::ServiceContainer& service_container, nox::Vector<OrderedMethod>& methods)const;

		void AddMethods(Stage stage, nox::detail::updater_graph::NodeTrigger trigger, const nox::NodeDescriptor& node_descriptor, nox::World& world, const nox::ServiceContainer& service_container);
		void AddNode(Stage stage, const nox::NodeDescriptor& node_descriptor, const nox::detail::updater_graph::NodeMethod& method, nox::World& world, const nox::ServiceContainer& service_container);

		/// @brief 前回調べた後に増えたArchetypeを、Queryと照らし合わせる
		void UpdateEntityQueries();
		void ExecuteEntityNode(const Node& node);

		/// @brief 同じChunkの中で続く行について、メソッドを呼ぶ
		/// @param args Service などの、行ごとに変わらない引数を入れてあるもの
		static void InvokeRows(const Node& node, const EntityQuery& query, nox::uint32 column_offset, std::byte* chunk, nox::uint32 row, std::span<void*> args, nox::detail::updater_graph::NodeFrameContext& frame);

	private:
		nox::World* world_ = nullptr;
		nox::Vector<const nox::NodeDescriptor*> node_descriptors_;

		/// @brief 段階ごとの、実行する順のノード
		std::array<nox::Vector<Node>, static_cast<std::size_t>(Stage::_Max)> nodes_;

		/// @brief 全ノードの引数の実体。Node::argsはこの中を指す
		nox::Vector<void*> args_;

		nox::Vector<EntityQuery> entity_queries_;
		/// @brief entity_queries_と照らし合わせたArchetypeの数
		nox::uint32 checked_archetype_count_ = 0u;

		nox::Vector<nox::detail::EntityCommandBuffer> command_buffers_;

#if NOX_DEVELOP
		/// @brief nodes_と同じ並びの、ノードの元になったメソッド。実行には使わない
		std::array<nox::Vector<OrderedMethod>, static_cast<std::size_t>(Stage::_Max)> node_methods_;
#endif // NOX_DEVELOP
	};
}
