//	Copyright (c) 2023-2026 noxitro
//	SPDX-License-Identifier: MIT

///	@file	world.h
///	@brief	world
#pragma once
#include	"entity.h"
#include	"component_id.h"
#include	"entity_commands.h"
#include	"updater_graph.h"
#include	"service_container.h"

namespace nox
{
	/// @brief	Worldはプロセスに複数存在可能
	///			GameWorld, EditorWorld, MeshPreviewWorldなど。各worldは任意のmoduleを持つことができる。
	class World final
	{
		friend class nox::UpdaterGraph;
		friend class nox::EntityCommands;
	private:
		/// @brief	Archetypeの識別値
		///	@details	ArchetypeIdは31bitで表現する
		enum class ArchetypeId : nox::uint32 {};

		static constexpr nox::uint8 kArchetypeIdBitWidth = 31u;
		/// @brief 空のArchetypeのID。Componentが1つもないEntityが所属する。
		static constexpr ArchetypeId kEmptyArchetypeId = ArchetypeId{ 0u };
		/// @brief 無効なArchetypeのID。存在しないArchetypeを表す
		static constexpr ArchetypeId kInvalidArchetypeId = ArchetypeId{ (1u << kArchetypeIdBitWidth) - 1u };

		static constexpr nox::uint32 kInvalidIndex = std::numeric_limits<nox::uint32>::max();

		struct Detail;

		/// @brief Componentの物理配置を表すArchetype
		class Archetype;

		struct EntityRecord final
		{
			/// @brief 世代番号(破棄/再利用で更新され、stale handleの検出に使う)
			nox::uint32 generation;
			/// @brief 所属するArchetypeのID。破棄済みか、生成を積んだだけでまだ反映していなければkInvalidArchetypeId
			ArchetypeId archetype_id : kArchetypeIdBitWidth;
			/// @brief Archetype内のcomponentsのrow番号
			nox::uint32 row;
			/// @brief entity_changes_の位置。前回のAddの段階から構造が変わっていなければkInvalidIndex
			nox::uint32 change_index;
		};

		/// @brief		前回のAddの段階から後に、構造が変わったentity
		/// @details	どのQueryに「入った」と知らせてあるか (Addを呼んで、まだRemoveを呼んでいないか) を、2つのArchetypeで表す。
		///				必須の型をkeptが全て持ち、除外の型をtouchedが1つも持たないQueryが、知らせてあるQueryになる。
		///				途中で外して付け直したComponentはkeptから消えるので、RemoveとAddが対で呼ばれる
		struct EntityChange final
		{
			nox::Entity entity;
			/// @brief 知らせた時点から、ずっと持っている型。まだ1度も知らせていなければkInvalidArchetypeId
			ArchetypeId kept_archetype_id;
			/// @brief 知らせた時点から、1度でも持った型
			ArchetypeId touched_archetype_id;

			//	ここから下は、これから反映する変更の結果。反映が終わると、上の値と所属するArchetypeに一致する

			/// @brief 反映した後に所属するArchetype。破棄するならkInvalidArchetypeId
			ArchetypeId next_archetype_id;
			ArchetypeId next_kept_archetype_id;
			ArchetypeId next_touched_archetype_id;
		};
	public:
		World();
		~World();

		/// @brief 全てのmoduleを登録して、Serviceを初期化する
		void Init();
		/// @brief 指定したmoduleだけを登録して、Serviceを初期化する
		void Init(const std::span<const nox::reflection::Type*const> module_types);
		template<class... ModuleTypes>
		void Init()
		{
			constexpr std::array<const nox::reflection::Type*, sizeof...(ModuleTypes)> module_types{ &nox::reflection::Typeof<ModuleTypes>()... };
			Init(module_types);
		}

		/// @brief 1 tick 分だけ進める
		void Update();

		/// @brief		Serviceを取得する
		/// @details	エンジン内部用。Service / System / Logic のメソッドでは、使うServiceを引数で受け取ること
		/// @return 登録されていなければnullptr
		template<std::derived_from<nox::detail::ServiceBase> T>
		inline T* GetService()const noexcept
		{
			return service_container_.Get<T>();
		}
		inline nox::detail::ServiceBase* GetService(const nox::reflection::Type& type)const noexcept
		{
			return service_container_.Get(type);
		}

		//	CreateEntity() / Delete() / AddComponent() / RemoveComponent() は、その場で反映する。
		//	entityを回している最中に構造を変えられないので、Update() の中からは呼べない。Update() の中では、
		//	引数で受け取るnox::EntityCommandsか、GetEntityCommands() に積むこと

		nox::Entity CreateEntity();
		void Delete(nox::Entity entity);
		bool IsAlive(nox::Entity entity)const noexcept;

		/// @brief component (か EntityLogic) を追加する。中身は0で埋める。
		/// @return 追加したcomponent。既に同じ型を持っているか、entityが生きていなければ何もせずnullptrを返す。次に構造を変えるまで有効
		void* AddComponent(nox::Entity entity, nox::ComponentId component_id);
		inline void* AddComponent(const nox::Entity entity, const nox::reflection::Type& type)
		{
			return AddComponent(entity, nox::detail::GetComponentId(type));
		}
		template<class T>
		inline T* AddComponent(const nox::Entity entity)
		{
			return static_cast<T*>(AddComponent(entity, nox::detail::GetComponentId<T>()));
		}

		template<class T>
		inline T* AddComponent(const nox::Entity entity, const T& component)
		{
			T*const ptr = AddComponent<T>(entity);
			if constexpr (std::is_empty_v<T> == false)
			{
				if (ptr)
				{
					*ptr = component;
				}
			}
			return ptr;
		}

		/// @brief component (か EntityLogic) を外す。持っていなければ何もしない
		void RemoveComponent(nox::Entity entity, nox::ComponentId component_id);
		inline void RemoveComponent(const nox::Entity entity, const nox::reflection::Type& type)
		{
			RemoveComponent(entity, nox::detail::GetComponentId(type));
		}
		template<class T>
		inline void RemoveComponent(const nox::Entity entity)
		{
			RemoveComponent(entity, nox::detail::GetComponentId<T>());
		}

		/// @return 持っていないか、entityが生きていなければnullptr
		void* GetComponent(nox::Entity entity, nox::ComponentId component_id)noexcept;
		const void* GetComponent(nox::Entity entity, nox::ComponentId component_id)const noexcept;
		inline void* GetComponent(const nox::Entity entity, const nox::reflection::Type& type)noexcept
		{
			return GetComponent(entity, nox::detail::GetComponentId(type));
		}
		inline const void* GetComponent(const nox::Entity entity, const nox::reflection::Type& type)const noexcept
		{
			return GetComponent(entity, nox::detail::GetComponentId(type));
		}
		template<class T>
		inline T* GetComponent(const nox::Entity entity)noexcept
		{
			return static_cast<T*>(GetComponent(entity, nox::detail::GetComponentId<T>()));
		}
		template<class T>
		inline const T* GetComponent(const nox::Entity entity)const noexcept
		{
			return static_cast<const T*>(GetComponent(entity, nox::detail::GetComponentId<T>()));
		}

		/// @brief		ノードの外から構造変更を積む窓口
		/// @details	Worldを丸ごと受け取るServiceのように、専用のバッファを引数で受け取れない処理が使う。
		///				そのtickの最後に、どのノードのバッファよりも先に反映する
		[[nodiscard]] inline nox::EntityCommands GetEntityCommands()noexcept
		{
			return nox::EntityCommands(*this, entity_command_buffer_);
		}

#if NOX_DEVELOP
		/// @brief 実行順のグラフを組み立てて返す。Editorへ見せるためのもの
		[[nodiscard]] inline nox::UpdaterGraph::OrderGraph CollectOrderGraph()const
		{
			return updater_graph_.CollectOrderGraph(service_container_);
		}
#endif // NOX_DEVELOP

		/// @brief runtimeで一度だけ呼ぶ初期化
		static void GlobalInitialize();
		/// @brief runtimeで一度だけ呼ぶ終了処理
		static void GlobalTerminate();
	private:
		/// @brief entityの番号だけを決める。どのArchetypeにも所属させないので、反映するまでIsAlive() はfalse
		nox::Entity ReserveEntity();

		/// @brief 前回のAddの段階から後にQueryへ入ったentityについて、Addのメソッドを呼ぶ
		void NotifyAddedEntities();
		/// @brief 積んだ構造変更について、Queryから出るentityのRemoveのメソッドを呼んでから、まとめて反映する
		void ApplyEntityCommands();

		//	UpdaterGraphが、Queryに一致するArchetypeを調べて、行を回すために使う
		nox::uint32 GetArchetypeCount()const noexcept;
		std::span<const nox::ComponentId> GetComponentIdList(nox::uint32 archetype_index)const noexcept;
		nox::detail::updater_graph::ArchetypeColumn GetArchetypeColumn(nox::uint32 archetype_index, nox::ComponentId component_id)const noexcept;
		nox::detail::updater_graph::ArchetypeRows GetArchetypeRows(nox::uint32 archetype_index)const noexcept;

	private:
		nox::Vector<EntityRecord> entity_records_;
		nox::Vector<nox::uint32> free_entities_;

		nox::Vector<nox::World::Archetype*> archetypes_;

		/// @brief 前回のAddの段階から後に、構造が変わったentity
		nox::Vector<EntityChange> entity_changes_;
		/// @brief entity_changes_から作る、Add / Removeの対象の行。毎回確保しないように使い回す
		nox::Vector<nox::detail::updater_graph::EntityTransition> entity_transitions_;
		/// @brief ノードの外から積む構造変更
		nox::detail::EntityCommandBuffer entity_command_buffer_;
		/// @brief Update() の途中か
		bool is_updating_ = false;

		/// @brief EmptyArchetypeのバッファ
		std::array<std::byte, 256> empty_archetype_buffer_;

		nox::UpdaterGraph updater_graph_;
		nox::ServiceContainer service_container_;
	};
}