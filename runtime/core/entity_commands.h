//	Copyright (c) 2023-2026 noxitro
//	SPDX-License-Identifier: MIT

///	@file	entity_commands.h
///	@brief	entity_commands
#pragma once
#include	"entity.h"
#include	"component_id.h"

namespace nox
{
	class World;

	namespace detail
	{
		/// @brief 積んだ構造変更1件
		struct EntityCommand final
		{
			enum class Kind : nox::uint8
			{
				Create,
				Delete,
				AddComponent,
				RemoveComponent,
			};

			static constexpr nox::uint32 kNoValue = std::numeric_limits<nox::uint32>::max();

			nox::Entity entity;
			/// @brief 初期値の位置。初期値が無ければkNoValue
			nox::uint32 value_offset;
			nox::ComponentId component_id;
			Kind kind;
			/// @brief 反映のときに、Componentを実際に足すことになったか
			bool is_added;
		};

		/// @brief		ノード1つ分の構造変更のバッファ
		/// @details	反映した後も領域を手放さないので、積む量がそれまでの最大を超えたときだけ確保が起きる
		struct EntityCommandBuffer final
		{
			nox::Vector<nox::detail::EntityCommand> commands;
			/// @brief Componentの初期値を詰めて並べたもの
			nox::Vector<std::byte> values;
		};
	}

	/// @brief		entityの生成・破棄と、Component / EntityLogicの追加・削除を積む窓口
	/// @details	EntitySystem / EntityLogicのメソッドに引数 (nox::EntityCommands&) で渡される。
	///				積んだものは、そのtickの最後に、ノードの実行順、同じノードの中では積んだ順に反映する。
	///				反映したものがほかのEntitySystem / EntityLogicから見えるのは、次のtickから
	class EntityCommands final
	{
	public:
		inline explicit EntityCommands(nox::World& world, nox::detail::EntityCommandBuffer& buffer)noexcept :
			world_(world),
			buffer_(buffer)
		{
		}
		EntityCommands(const EntityCommands&)noexcept = delete;
		EntityCommands(EntityCommands&&)noexcept = delete;

		/// @brief entityを生成する。返したentityには、すぐにAddComponent()を積める
		[[nodiscard]] nox::Entity CreateEntity();
		void Delete(nox::Entity entity);

		/// @brief 0で埋めたComponent (か EntityLogic) を追加する。既に持っていれば何もしない
		template<class T>
		inline void AddComponent(const nox::Entity entity)
		{
			PushAddComponent(entity, nox::detail::GetComponentId<T>(), {});
		}

		/// @brief 初期値を渡してComponentを追加する。既に持っていれば何もしない
		template<class T>
		inline void AddComponent(const nox::Entity entity, const T& component)
		{
			if constexpr (std::is_empty_v<T>)
			{
				AddComponent<T>(entity);
			}
			else
			{
				PushAddComponent(entity, nox::detail::GetComponentId<T>(), std::as_bytes(std::span<const T, 1>(&component, 1)));
			}
		}

		template<class T>
		inline void RemoveComponent(const nox::Entity entity)
		{
			PushRemoveComponent(entity, nox::detail::GetComponentId<T>());
		}

	private:
		void PushAddComponent(nox::Entity entity, nox::ComponentId component_id, std::span<const std::byte> value);
		void PushRemoveComponent(nox::Entity entity, nox::ComponentId component_id);

	private:
		nox::World& world_;
		nox::detail::EntityCommandBuffer& buffer_;
	};
}
