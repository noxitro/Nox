//	Copyright (c) 2023-2026 noxitro
//	SPDX-License-Identifier: MIT

///	@file	world.cpp
///	@brief	world
#include	"pch.h"
#include	"world.h"
#include	<bit>
#include	<bitset>

#include	"world_registery.h"
#include	"node_descriptor.h"
#include	"engine_module.h"

namespace nox
{
	namespace
	{
		/// @brief archetypeが持てる最大コンポーネント数
		inline constexpr nox::uint16 kArchetypeComponentMaxCount = 255;

		class ComponentTypeSet final
		{
			static constexpr nox::uint64 kGoldenRatio64 = 0x9e3779b97f4a7c15ull;
		public:
			static constexpr nox::uint8 Capacity = 255;
		public:
			inline constexpr ComponentTypeSet(std::span<const nox::uint16> component_id_list)noexcept:
				component_indices_([](std::span<const nox::uint16> component_id_list)constexpr noexcept->auto {
				std::array<nox::uint16, Capacity> result{};
				for (std::size_t i = 0; i < component_id_list.size(); ++i)
				{
					result[i] = component_id_list[i];
				}
				return result;
					}(component_id_list)),
				summary_count_(static_cast<nox::uint8>(component_id_list.size()))
			{

			}

			bool Insert([[maybe_unused]] const nox::uint16 component_id)noexcept
			{
				//	TODO: 未実装
				return false;
			}

			bool Insert([[maybe_unused]] const std::span<const nox::uint16> component_id_list)noexcept
			{
				//	TODO: 未実装
				return false;
			}

			bool Contains([[maybe_unused]] const nox::uint16 component_id)const noexcept
			{
				//	TODO: 未実装
				return false;
			}

		private:
			std::array<nox::uint16, Capacity> component_indices_;
			/// @brief	集合に入っている型bit boolmfilter
			std::bitset<64> summary_bits_;
			nox::uint8 summary_count_;
		};
	}
}

class nox::World::Archetype final
{
	/// @brief Archetype内の1列の情報
	struct Column final
	{
		/// @brief Chunk先頭からのオフセット
		nox::uint32 offset;
		/// @brief 1要素のバイト数
		nox::uint32 size;
	};

	/// @brief このArchetypeからの接続先情報
	struct Edge final
	{
		/// @brief 遷移先のArchetypeのID
		ArchetypeId archetype_id : nox::World::kArchetypeIdBitWidth;
		/// @brief 追加/削除されたcomponentのid
		nox::ComponentId component_id;
	};

	/// @brief 空の型の列。値を持たないので、どの行もChunkの末尾の同じ場所を指す
	inline static constexpr nox::uint32 kEmptyColumnByteSize = 16u;
	/// @brief 1chunkのサイズ
	inline static constexpr nox::uint32 kChunkByteSize = 16u * 1024u;
	/// @brief Chunkの先頭のアラインメント。Componentのアラインメントの上限(16)に合わせる
	inline static constexpr nox::uint32 kChunkAlignment = 16u;
	inline static constexpr nox::uint32 kInvalidColumn = std::numeric_limits<nox::uint32>::max();
public:
	Archetype()noexcept = delete;
	inline explicit Archetype(const std::span<const nox::ComponentId> component_id_list)noexcept:
		component_id_list_(std::from_range, component_id_list),
		entity_count_(0u)
	{
		NOX_ASSERT(std::ranges::is_sorted(component_id_list), u8"Component IDは昇順で渡してください");
		NOX_ASSERT(component_id_list.size() <= kArchetypeComponentMaxCount, u8"1Archetypeが持てるComponentの数を超えました");

		//	1行あたりのバイト数と、列ごとのアラインメント調整で出る余白の上限
		nox::uint32 row_stride = static_cast<nox::uint32>(sizeof(nox::Entity));
		nox::uint32 padding_budget = 0u;
		for (const nox::ComponentId component_id : component_id_list)
		{
			const nox::reflection::Type& type = nox::detail::GetComponentType(component_id);
			NOX_ASSERT(type.IsTypeAttributeFlag(nox::reflection::TypeAttributeFlag::TrivialCopyable), u8"entityに付ける型は、trivially copyableである必要があります: {0}", type.GetTypeName());
			NOX_ASSERT(type.GetAlignmentOf() <= kChunkAlignment, u8"entityに付ける型のアラインメントは16byte以下である必要があります: {0}", type.GetTypeName());
			if (type.IsTypeAttributeFlag(nox::reflection::TypeAttributeFlag::Empty))
			{
				continue;
			}
			row_stride += type.GetTypeSize();
			padding_budget += type.GetAlignmentOf();
		}

		NOX_ASSERT(row_stride + padding_budget + kEmptyColumnByteSize <= kChunkByteSize, u8"Componentの合計サイズがChunkに収まりません");
		chunk_capacity_ = (kChunkByteSize - kEmptyColumnByteSize - padding_budget) / row_stride;

		columns_.reserve(component_id_list.size());
		nox::uint32 offset = chunk_capacity_ * static_cast<nox::uint32>(sizeof(nox::Entity));
		for (const nox::ComponentId component_id : component_id_list)
		{
			const nox::reflection::Type& type = nox::detail::GetComponentType(component_id);
			if (type.IsTypeAttributeFlag(nox::reflection::TypeAttributeFlag::Empty))
			{
				columns_.emplace_back(Column{ .offset = kChunkByteSize - kEmptyColumnByteSize, .size = 0u });
				continue;
			}
			offset = nox::memory::AlignUp(offset, type.GetAlignmentOf());
			columns_.emplace_back(Column{ .offset = offset, .size = type.GetTypeSize() });
			offset += chunk_capacity_ * type.GetTypeSize();
		}
		NOX_ASSERT(offset <= kChunkByteSize - kEmptyColumnByteSize, u8"Chunkのレイアウト計算が破綻しています");
	}
	Archetype(const Archetype&)noexcept = delete;
	Archetype(Archetype&&)noexcept = delete;
	~Archetype()
	{
		for (std::byte* const chunk : chunks_)
		{
			nox::memory::Deallocate(chunk, kChunkAlignment);
		}
	}

	inline constexpr std::span<const nox::ComponentId> GetComponentIdList()const noexcept
	{
		return component_id_list_;
	}

	inline constexpr bool ContainsComponent(const nox::ComponentId component_id)const noexcept
	{
		return std::ranges::binary_search(component_id_list_, component_id);
	}

	[[nodiscard]] inline constexpr nox::uint32 GetEntityCount()const noexcept
	{
		return entity_count_;
	}

	[[nodiscard]] inline constexpr nox::uint32 FindColumn(const nox::ComponentId component_id)const noexcept
	{
		const auto it = std::ranges::lower_bound(component_id_list_, component_id);
		if (it == component_id_list_.end() || *it != component_id)
		{
			return kInvalidColumn;
		}
		return static_cast<nox::uint32>(std::ranges::distance(component_id_list_.begin(), it));
	}

	[[nodiscard]] inline nox::uint32 GetColumnSize(const nox::uint32 column)const noexcept
	{
		return columns_[column].size;
	}

	[[nodiscard]] inline nox::uint32 GetColumnOffset(const nox::uint32 column)const noexcept
	{
		return columns_[column].offset;
	}

	[[nodiscard]] inline nox::uint32 GetChunkCapacity()const noexcept
	{
		return chunk_capacity_;
	}

	[[nodiscard]] inline std::byte* const* GetChunks()const noexcept
	{
		return chunks_.data();
	}

	template<class Self> requires std::same_as<std::remove_const_t<Self>, Archetype>
	[[nodiscard]] inline constexpr auto GetComponentPtr(this Self& self, const nox::uint32 column, const nox::uint32 row)noexcept
		-> std::conditional_t<std::is_const_v<Self>, const std::byte*, std::byte*>
	{
		
		NOX_ASSERT(row < self.entity_count_, u8"行が範囲外です");
		const Column& info = self.columns_[column];

		//	1chunkの先頭アドレス + chunk内のオフセット + row * 1要素のバイト数
		std::byte* const chunk = self.chunks_[row / self.chunk_capacity_];
		return chunk + info.offset + static_cast<std::size_t>(row % self.chunk_capacity_) * info.size;
	}

	template<class Self> requires std::same_as<std::remove_const_t<Self>, Archetype>
	[[nodiscard]] inline constexpr auto GetComponentPtr(this Self& self, nox::ComponentId component_id, const nox::uint32 row)noexcept
		-> std::conditional_t<std::is_const_v<Self>, const std::byte*, std::byte*>
	{
		const nox::uint32 column = self.FindColumn(component_id);
		if (column == kInvalidColumn)
		{
			return nullptr;
		}
		return self.GetComponentPtr(column, row);
	}

	template<class Self> requires std::same_as<std::remove_const_t<Self>, Archetype>
	[[nodiscard]] inline constexpr auto GetEntity(this Self& self, const nox::uint32 row)noexcept
		-> std::conditional_t<std::is_const_v<Self>, const nox::Entity&, nox::Entity&>
	{
		NOX_ASSERT(row < self.entity_count_, u8"行が範囲外です");
		return reinterpret_cast<nox::Entity*>(self.chunks_[row / self.chunk_capacity_])[row % self.chunk_capacity_];
	}

	/// @brief Componentを1つ足した先か、外した先のArchetypeを探す。持っている型なら外した先、持っていない型なら足した先になる
	inline ArchetypeId FindEdgeArchetypeId(const nox::ComponentId component_id)noexcept
	{
		for (nox::World::Archetype::Edge& edge : edges_)
		{
			if (edge.component_id == component_id)
			{
				return edge.archetype_id;
			}
		}
		return nox::World::kInvalidArchetypeId;
	}

	inline void AddEdge(const ArchetypeId archetype_id, const nox::ComponentId component_id)noexcept
	{
		NOX_ASSERT(FindEdgeArchetypeId(component_id) == nox::World::kInvalidArchetypeId, u8"同じComponentのエッジを二重に登録しようとしました");
		edges_.emplace_back(nox::World::Archetype::Edge{ .archetype_id = archetype_id, .component_id = component_id });
	}

	/// @brief 行を足す。Componentの中身は初期化しない
	[[nodiscard]] inline nox::uint32 AddEntity(const nox::Entity entity)noexcept
	{
		//	削除は末尾との入れ替えで詰めるので、空きは常に末尾のChunkにしかない
		if (entity_count_ == static_cast<nox::uint32>(chunks_.size()) * chunk_capacity_)
		{
			chunks_.emplace_back(static_cast<std::byte*>(nox::memory::Allocate(kChunkByteSize, kChunkAlignment, nox::memory::InstanceType::Other)));
		}
		
		const nox::uint32 row = entity_count_++;
		std::construct_at(&GetEntity(row), entity);
		return row;
	}

	/// @brief 行を消す。空いた行には末尾の行を移して詰める。Chunkは次に増えたときのために手放さない
	/// @return 移した行のentity。末尾の行を消したときは、消したentity自身
	inline nox::Entity RemoveRow(const nox::uint32 row)noexcept
	{
		const nox::uint32 last_row = entity_count_ - 1u;
		const nox::Entity last_entity = GetEntity(last_row);
		if (row != last_row)
		{
			GetEntity(row) = last_entity;
			for (nox::uint32 column = 0u; column < static_cast<nox::uint32>(columns_.size()); ++column)
			{
				if (const nox::uint32 size = columns_[column].size; size != 0u)
				{
					std::memcpy(GetComponentPtr(column, row), GetComponentPtr(column, last_row), size);
				}
			}
		}
		--entity_count_;
		return last_entity;
	}

private:
	const nox::Vector<nox::ComponentId> component_id_list_;
	nox::Vector<Column> columns_;

	/// @brief このArchetypeに接続しているArchetypeのIDリスト
	nox::Vector<typename nox::World::Archetype::Edge> edges_;

	nox::uint32 entity_count_;
	/// @brief 1chunkに入る行数
	nox::uint32 chunk_capacity_;

	/// @brief バッファ
	nox::Vector<std::byte*> chunks_;
};

struct nox::World::Detail final
{
	Detail()noexcept = delete;

	using EntityTransition = nox::detail::updater_graph::EntityTransition;
	using QueryMembership = nox::detail::updater_graph::QueryMembership;

	static inline nox::World::Archetype& GetArchetype(const nox::World& self, const ArchetypeId archetype_id)noexcept
	{
		return *self.archetypes_[nox::util::ToUnderlying(archetype_id)];
	}

	static inline nox::World::Archetype* AllocArchetype(const std::span<const nox::ComponentId> component_id_list)
	{
		return new nox::World::Archetype(component_id_list);
	}

	/// @brief 持っていない型なら足した先、持っている型なら外した先のArchetypeを取得する。無ければ作る
	static ArchetypeId GetToggledArchetypeId(nox::World& self, const ArchetypeId archetype_id, const nox::ComponentId component_id)
	{
		nox::World::Archetype& archetype = GetArchetype(self, archetype_id);
		if (const ArchetypeId edge_archetype_id = archetype.FindEdgeArchetypeId(component_id); edge_archetype_id != nox::World::kInvalidArchetypeId)
		{
			return edge_archetype_id;
		}

		//	昇順のまま、1つ足すか外す
		std::array<nox::ComponentId, kArchetypeComponentMaxCount + 1u> buffer;
		const std::span<const nox::ComponentId> src_list = archetype.GetComponentIdList();
		const auto position = std::ranges::lower_bound(src_list, component_id);
		auto buffer_end = std::ranges::copy(src_list.begin(), position, buffer.begin()).out;
		if (position != src_list.end() && *position == component_id)
		{
			buffer_end = std::ranges::copy(position + 1, src_list.end(), buffer_end).out;
		}
		else
		{
			*buffer_end++ = component_id;
			buffer_end = std::ranges::copy(position, src_list.end(), buffer_end).out;
		}
		const std::span<const nox::ComponentId> dst_list(buffer.begin(), buffer_end);

		//	足す順番が違っても、同じ構成なら同じArchetypeにする
		const auto it = std::ranges::find_if(self.archetypes_, [dst_list](const nox::World::Archetype* const other)noexcept
			{
				return std::ranges::equal(other->GetComponentIdList(), dst_list);
			});
		const ArchetypeId dst_archetype_id = ArchetypeId{ static_cast<nox::uint32>(std::ranges::distance(self.archetypes_.begin(), it)) };
		if (it == self.archetypes_.end())
		{
			self.archetypes_.emplace_back(AllocArchetype(dst_list));
		}

		archetype.AddEdge(dst_archetype_id, component_id);
		GetArchetype(self, dst_archetype_id).AddEdge(archetype_id, component_id);
		return dst_archetype_id;
	}

	/// @brief 行を消して、代わりに移ってきたentityの行番号を直す
	static void RemoveRow(nox::World& self, const nox::World::EntityRecord& record)noexcept
	{
		const nox::Entity moved_entity = GetArchetype(self, record.archetype_id).RemoveRow(record.row);
		self.entity_records_[moved_entity.index].row = record.row;
	}

	/// @brief entityを別のArchetypeへ移す。両方が持つComponentは引き継ぎ、新しく増えたComponentの中身は初期化しない
	static void MoveEntity(nox::World& self, const nox::Entity entity, const ArchetypeId dst_archetype_id)
	{
		nox::World::EntityRecord& record = self.entity_records_[entity.index];
		NOX_ASSERT(record.archetype_id != dst_archetype_id, u8"同じArchetypeに移動しようとしました");

		nox::World::Archetype& dst_archetype = GetArchetype(self, dst_archetype_id);
		const nox::uint32 dst_row = dst_archetype.AddEntity(entity);

		//	生成を積んだだけのentityは、まだ行を持っていない
		if (record.archetype_id != nox::World::kInvalidArchetypeId)
		{
			const nox::World::Archetype& src_archetype = GetArchetype(self, record.archetype_id);
			const std::span<const nox::ComponentId> src_list = src_archetype.GetComponentIdList();
			const std::span<const nox::ComponentId> dst_list = dst_archetype.GetComponentIdList();
			for (nox::uint32 src_column = 0u, dst_column = 0u; src_column < src_list.size() && dst_column < dst_list.size();)
			{
				if (src_list[src_column] < dst_list[dst_column])
				{
					++src_column;
				}
				else if (dst_list[dst_column] < src_list[src_column])
				{
					++dst_column;
				}
				else
				{
					if (const nox::uint32 size = src_archetype.GetColumnSize(src_column); size != 0u)
					{
						std::memcpy(dst_archetype.GetComponentPtr(dst_column, dst_row), src_archetype.GetComponentPtr(src_column, record.row), size);
					}
					++src_column;
					++dst_column;
				}
			}
			RemoveRow(self, record);
		}

		record.archetype_id = dst_archetype_id;
		record.row = dst_row;
	}

	/// @brief entityの番号を空ける。以後、古いnox::Entityは生きていないものとして扱われる
	static void ReleaseEntity(nox::World& self, const nox::Entity entity)
	{
		nox::World::EntityRecord& record = self.entity_records_[entity.index];
		++record.generation;
		record.archetype_id = nox::World::kInvalidArchetypeId;
		record.change_index = nox::World::kInvalidIndex;
		self.free_entities_.emplace_back(entity.index);
	}

#pragma region 構造変更
	static nox::World::EntityChange& GetOrAddChange(nox::World& self, const nox::Entity entity)
	{
		nox::World::EntityRecord& record = self.entity_records_[entity.index];
		if (record.change_index != nox::World::kInvalidIndex)
		{
			return self.entity_changes_[record.change_index];
		}

		//	まだ行を持っていないentityは、どのQueryにも知らせていない。それ以外は、今のArchetypeに一致するQueryに知らせてある
		const ArchetypeId archetype_id = record.archetype_id;
		record.change_index = static_cast<nox::uint32>(self.entity_changes_.size());
		return self.entity_changes_.emplace_back(nox::World::EntityChange{
			.entity = entity,
			.kept_archetype_id = archetype_id,
			.touched_archetype_id = archetype_id,
			.next_archetype_id = archetype_id == nox::World::kInvalidArchetypeId ? nox::World::kEmptyArchetypeId : archetype_id,
			.next_kept_archetype_id = archetype_id,
			.next_touched_archetype_id = archetype_id });
	}

	/// @return 既に持っていて、追加しないならfalse
	static bool PlanAddComponent(nox::World& self, nox::World::EntityChange& change, const nox::ComponentId component_id)
	{
		if (GetArchetype(self, change.next_archetype_id).ContainsComponent(component_id))
		{
			return false;
		}
		change.next_archetype_id = GetToggledArchetypeId(self, change.next_archetype_id, component_id);

		if (change.next_kept_archetype_id != nox::World::kInvalidArchetypeId &&
			GetArchetype(self, change.next_touched_archetype_id).ContainsComponent(component_id) == false)
		{
			change.next_touched_archetype_id = GetToggledArchetypeId(self, change.next_touched_archetype_id, component_id);
		}
		return true;
	}

	static void PlanRemoveComponent(nox::World& self, nox::World::EntityChange& change, const nox::ComponentId component_id)
	{
		if (GetArchetype(self, change.next_archetype_id).ContainsComponent(component_id) == false)
		{
			return;
		}
		change.next_archetype_id = GetToggledArchetypeId(self, change.next_archetype_id, component_id);

		if (change.next_kept_archetype_id != nox::World::kInvalidArchetypeId &&
			GetArchetype(self, change.next_kept_archetype_id).ContainsComponent(component_id))
		{
			change.next_kept_archetype_id = GetToggledArchetypeId(self, change.next_kept_archetype_id, component_id);
		}
	}

	static void PlanDelete(nox::World::EntityChange& change)noexcept
	{
		change.next_archetype_id = nox::World::kInvalidArchetypeId;
		change.next_kept_archetype_id = nox::World::kInvalidArchetypeId;
		change.next_touched_archetype_id = nox::World::kInvalidArchetypeId;
	}

	/// @brief 積んだ構造変更を順に辿り、entityごとに、反映した後の状態だけを求める
	static void PlanCommands(nox::World& self, nox::detail::EntityCommandBuffer& buffer)
	{
		for (nox::detail::EntityCommand& command : buffer.commands)
		{
			if (command.entity.index >= self.entity_records_.size() || self.entity_records_[command.entity.index].generation != command.entity.generation)
			{
				continue;
			}

			nox::World::EntityChange& change = GetOrAddChange(self, command.entity);
			if (change.next_archetype_id == nox::World::kInvalidArchetypeId)
			{
				//	この反映の中で、先に破棄が積まれている
				continue;
			}

			switch (command.kind)
			{
			case nox::detail::EntityCommand::Kind::Create:
				break;
			case nox::detail::EntityCommand::Kind::Delete:
				PlanDelete(change);
				break;
			case nox::detail::EntityCommand::Kind::AddComponent:
				command.is_added = PlanAddComponent(self, change, command.component_id);
				break;
			case nox::detail::EntityCommand::Kind::RemoveComponent:
				PlanRemoveComponent(self, change, command.component_id);
				break;
			}
		}
	}

	/// @brief 求めておいた状態へ、行を移す・消す
	static void ApplyChange(nox::World& self, nox::World::EntityChange& change)
	{
		const nox::World::EntityRecord& record = self.entity_records_[change.entity.index];
		if (record.generation != change.entity.generation)
		{
			return;
		}

		if (change.next_archetype_id == nox::World::kInvalidArchetypeId)
		{
			if (record.archetype_id != nox::World::kInvalidArchetypeId)
			{
				RemoveRow(self, record);
			}
			ReleaseEntity(self, change.entity);
			return;
		}

		if (record.archetype_id != change.next_archetype_id)
		{
			MoveEntity(self, change.entity, change.next_archetype_id);
		}
		change.kept_archetype_id = change.next_kept_archetype_id;
		change.touched_archetype_id = change.next_touched_archetype_id;
	}

	/// @brief 追加したComponentの中身を書く。同じComponentを付け直していれば、後に積んだものが残る
	static void ApplyValues(nox::World& self, const nox::detail::EntityCommandBuffer& buffer)noexcept
	{
		for (const nox::detail::EntityCommand& command : buffer.commands)
		{
			if (command.is_added == false)
			{
				continue;
			}

			const nox::World::EntityRecord& record = self.entity_records_[command.entity.index];
			if (record.generation != command.entity.generation)
			{
				continue;
			}

			nox::World::Archetype& archetype = GetArchetype(self, record.archetype_id);
			const nox::uint32 column = archetype.FindColumn(command.component_id);
			if (column == nox::World::kInvalidIndex)
			{
				//	この反映の中で、後から外している
				continue;
			}

			const nox::uint32 size = archetype.GetColumnSize(column);
			if (size == 0u)
			{
				continue;
			}

			std::byte* const component = archetype.GetComponentPtr(column, record.row);
			if (command.value_offset == nox::detail::EntityCommand::kNoValue)
			{
				std::memset(component, 0, size);
			}
			else
			{
				std::memcpy(component, buffer.values.data() + command.value_offset, size);
			}
		}
	}
#pragma endregion

#pragma region Add / Remove の対象
	static inline QueryMembership MakeMembership(const ArchetypeId kept_archetype_id, const ArchetypeId touched_archetype_id)noexcept
	{
		if (kept_archetype_id == nox::World::kInvalidArchetypeId)
		{
			return QueryMembership{ .kept_archetype_index = QueryMembership::kNone, .touched_archetype_index = QueryMembership::kNone };
		}
		return QueryMembership{
			.kept_archetype_index = nox::util::ToUnderlying(kept_archetype_id),
			.touched_archetype_index = nox::util::ToUnderlying(touched_archetype_id) };
	}

	static void AddTransition(nox::World& self, const nox::World::EntityRecord& record, const QueryMembership& before, const QueryMembership& after)
	{
		if (before != after)
		{
			self.entity_transitions_.emplace_back(EntityTransition{
				.archetype_index = nox::util::ToUnderlying(ArchetypeId{ record.archetype_id }),
				.row = record.row,
				.row_count = 1u,
				.before = before,
				.after = after });
		}
	}

	/// @brief 同じArchetypeの続く行を1つにまとめて、メソッドを呼ぶ
	static void ExecuteTransitions(nox::World& self, const nox::UpdaterGraph::Stage stage)
	{
		nox::Vector<EntityTransition>& transitions = self.entity_transitions_;
		if (transitions.empty())
		{
			return;
		}

		std::ranges::sort(transitions, {}, [](const EntityTransition& transition)noexcept
			{
				return std::pair(transition.archetype_index, transition.row);
			});

		std::size_t last = 0u;
		for (std::size_t i = 1u; i < transitions.size(); ++i)
		{
			EntityTransition& previous = transitions[last];
			const EntityTransition& current = transitions[i];
			const bool is_continued =
				previous.archetype_index == current.archetype_index &&
				previous.row + previous.row_count == current.row &&
				current.row % self.archetypes_[current.archetype_index]->GetChunkCapacity() != 0u &&
				previous.before == current.before &&
				previous.after == current.after;
			if (is_continued)
			{
				++previous.row_count;
			}
			else
			{
				transitions[++last] = current;
			}
		}

		self.updater_graph_.Execute(stage, std::span(transitions).first(last + 1u));
		transitions.clear();
	}

	/// @brief 反映するとQueryから出るentityについて、Removeのメソッドを呼ぶ
	static void NotifyRemovedEntities(nox::World& self, const std::span<const nox::World::EntityChange> changes)
	{
		if (self.updater_graph_.HasNodes(nox::UpdaterGraph::Stage::Remove) == false)
		{
			return;
		}

		for (const nox::World::EntityChange& change : changes)
		{
			//	まだ知らせていないentityは、出たことも知らせない
			if (change.kept_archetype_id == nox::World::kInvalidArchetypeId)
			{
				continue;
			}

			const nox::World::EntityRecord& record = self.entity_records_[change.entity.index];
			if (record.generation == change.entity.generation)
			{
				AddTransition(self, record,
					MakeMembership(change.kept_archetype_id, change.touched_archetype_id),
					MakeMembership(change.next_kept_archetype_id, change.next_touched_archetype_id));
			}
		}
		ExecuteTransitions(self, nox::UpdaterGraph::Stage::Remove);
	}
#pragma endregion
};

nox::World::World():
	empty_archetype_buffer_{ std::byte{} }
{
	static_assert(sizeof(nox::World::Archetype) <= sizeof(decltype(empty_archetype_buffer_)), "空のArchetypeのバッファが小さすぎます");

	nox::World::Archetype*const empty_archetype = std::construct_at(reinterpret_cast<nox::World::Archetype*>(empty_archetype_buffer_.data()), std::span<const nox::ComponentId>{});
	archetypes_.emplace_back(empty_archetype);
}

nox::World::~World()
{
	updater_graph_.Execute(nox::UpdaterGraph::Stage::Terminate);

	for (nox::World::Archetype* const archetype : archetypes_ | std::views::drop(1))
	{
		delete archetype;
	}
	std::destroy_at(reinterpret_cast<nox::World::Archetype*>(empty_archetype_buffer_.data()));
}

void nox::World::Init()
{
	nox::Vector<const nox::reflection::Type*> module_types;

	//	TODO:全moduleを収集してるので、今後直す
	nox::reflection::ForeachDerivedClassInfoList(
		nox::reflection::Typeof<nox::EngineModule>(),
		[&module_types](const nox::reflection::ClassInfo& class_info)
		{
			module_types.emplace_back(&class_info.GetType());
		});

	Init(module_types);
}

void nox::World::Init(const std::span<const nox::reflection::Type* const> module_types)
{
	//	1つのmoduleが登録できる数。伸ばすと確保し直した分だけバッファを使い切るので、最初に取っておく。
	//	デバッグ版の標準ライブラリは管理用の小さな領域も同じバッファから取るので、少し余裕を持たせる
	static constexpr std::size_t kMaxNodeDescriptorCount = 256u;
	nox::StackAllocVector<const nox::NodeDescriptor*, kMaxNodeDescriptorCount * sizeof(const nox::NodeDescriptor*) + 64u> node_descriptors;
	node_descriptors->reserve(kMaxNodeDescriptorCount);
	nox::WorldRegistery registery(node_descriptors.GetContainer(), service_container_);

	for (const nox::reflection::Type* const module_type : module_types)
	{
		auto* const module = static_cast<nox::EngineModule*>(module_type->CreateObject());
		NOX_ASSERT(module != nullptr, u8"EngineModuleの生成に失敗しました: {0}", module_type->GetTypeName());

		module->Register(registery);
		updater_graph_.Add(node_descriptors.GetContainer());

		delete module;

		node_descriptors->clear();
	}

	if (updater_graph_.Build(*this, service_container_) == false)
	{
		//	宣言の誤りなので、理由をログに残して起動をやめる
		std::abort();
	}

	updater_graph_.Execute(nox::UpdaterGraph::Stage::Init);
}

void nox::World::Update()
{
	NOX_ASSERT(is_updating_ == false, u8"Update() の中からUpdate() は呼べません");
	is_updating_ = true;

	NotifyAddedEntities();
	updater_graph_.Execute(nox::UpdaterGraph::Stage::Update);
	ApplyEntityCommands();

	is_updating_ = false;
}

void nox::World::NotifyAddedEntities()
{
	if (entity_changes_.empty())
	{
		return;
	}

	const bool has_nodes = updater_graph_.HasNodes(nox::UpdaterGraph::Stage::Add);
	for (const nox::World::EntityChange& change : entity_changes_)
	{
		nox::World::EntityRecord& record = entity_records_[change.entity.index];
		if (record.generation != change.entity.generation)
		{
			continue;
		}

		record.change_index = kInvalidIndex;
		if (has_nodes)
		{
			nox::World::Detail::AddTransition(*this, record,
				nox::World::Detail::MakeMembership(change.kept_archetype_id, change.touched_archetype_id),
				nox::World::Detail::MakeMembership(record.archetype_id, record.archetype_id));
		}
	}
	entity_changes_.clear();

	nox::World::Detail::ExecuteTransitions(*this, nox::UpdaterGraph::Stage::Add);
}

void nox::World::ApplyEntityCommands()
{
	const std::span<nox::detail::EntityCommandBuffer> node_buffers = updater_graph_.GetCommandBuffers();

	nox::World::Detail::PlanCommands(*this, entity_command_buffer_);
	for (nox::detail::EntityCommandBuffer& buffer : node_buffers)
	{
		nox::World::Detail::PlanCommands(*this, buffer);
	}
	if (entity_changes_.empty() == false)
	{
		nox::World::Detail::NotifyRemovedEntities(*this, entity_changes_);
		for (nox::World::EntityChange& change : entity_changes_)
		{
			nox::World::Detail::ApplyChange(*this, change);
		}
	}

	const auto apply_values = [this](nox::detail::EntityCommandBuffer& buffer)
		{
			nox::World::Detail::ApplyValues(*this, buffer);
			buffer.commands.clear();
			buffer.values.clear();
		};
	apply_values(entity_command_buffer_);
	std::ranges::for_each(node_buffers, apply_values);
}

nox::Entity nox::World::ReserveEntity()
{
	if (free_entities_.empty())
	{
		const nox::uint32 entity_index = static_cast<nox::uint32>(entity_records_.size());
		entity_records_.emplace_back(nox::World::EntityRecord{ 
			.generation = 0u, 
			.archetype_id = nox::World::kInvalidArchetypeId,
			.row = 0u,
			.change_index = nox::World::kInvalidIndex }
			);
		return nox::Entity{ .generation = 0u, .index = entity_index };
	}
	else
	{
		const nox::uint32 entity_index = free_entities_.back();
		free_entities_.pop_back();

		const nox::World::EntityRecord& record = entity_records_[entity_index];
		return nox::Entity{ .generation = record.generation, .index = entity_index };
	}
}

nox::Entity nox::World::CreateEntity()
{
	NOX_ASSERT(is_updating_ == false, u8"Update() の中では、nox::EntityCommandsに積んでください");

	const nox::Entity entity = ReserveEntity();
	nox::World::Detail::ApplyChange(*this, nox::World::Detail::GetOrAddChange(*this, entity));
	return entity;
}

void nox::World::Delete(const nox::Entity entity)
{
	NOX_ASSERT(is_updating_ == false, u8"Update() の中では、nox::EntityCommandsに積んでください");
	if (IsAlive(entity) == false)
	{
		return;
	}

	nox::World::EntityChange& change = nox::World::Detail::GetOrAddChange(*this, entity);
	nox::World::Detail::PlanDelete(change);
	nox::World::Detail::NotifyRemovedEntities(*this, std::span(&change, 1u));
	nox::World::Detail::ApplyChange(*this, change);

	//	Update() を呼ばないまま生成と破棄を繰り返しても、記録が溜まらないように、末尾と入れ替えて消す
	if (&change != &entity_changes_.back())
	{
		change = entity_changes_.back();
		if (nox::World::EntityRecord& record = entity_records_[change.entity.index]; record.generation == change.entity.generation)
		{
			record.change_index = static_cast<nox::uint32>(&change - entity_changes_.data());
		}
	}
	entity_changes_.pop_back();
}

bool nox::World::IsAlive(const nox::Entity entity)const noexcept
{
	if (entity.index >= entity_records_.size())
	{
		return false;
	}
	const nox::World::EntityRecord& record = entity_records_[entity.index];
	return record.generation == entity.generation && record.archetype_id != nox::World::kInvalidArchetypeId;
}

void* nox::World::AddComponent(const nox::Entity entity, const nox::ComponentId component_id)
{
	NOX_ASSERT(is_updating_ == false, u8"Update() の中では、nox::EntityCommandsに積んでください");
	if (IsAlive(entity) == false)
	{
		return nullptr;
	}

	const nox::World::EntityRecord& record = entity_records_[entity.index];
	if (nox::World::Detail::GetArchetype(*this, record.archetype_id).ContainsComponent(component_id))
	{
		return nullptr;
	}

	nox::World::EntityChange& change = nox::World::Detail::GetOrAddChange(*this, entity);
	nox::World::Detail::PlanAddComponent(*this, change, component_id);
	nox::World::Detail::NotifyRemovedEntities(*this, std::span(&change, 1u));
	nox::World::Detail::ApplyChange(*this, change);

	nox::World::Archetype& archetype = nox::World::Detail::GetArchetype(*this, record.archetype_id);
	const nox::uint32 column = archetype.FindColumn(component_id);
	std::byte* const component = archetype.GetComponentPtr(column, record.row);
	std::memset(component, 0, archetype.GetColumnSize(column));
	return component;
}

void nox::World::RemoveComponent(const nox::Entity entity, const nox::ComponentId component_id)
{
	NOX_ASSERT(is_updating_ == false, u8"Update() の中では、nox::EntityCommandsに積んでください");
	if (IsAlive(entity) == false)
	{
		return;
	}

	const nox::World::EntityRecord& record = entity_records_[entity.index];
	if (nox::World::Detail::GetArchetype(*this, record.archetype_id).ContainsComponent(component_id) == false)
	{
		return;
	}

	nox::World::EntityChange& change = nox::World::Detail::GetOrAddChange(*this, entity);
	nox::World::Detail::PlanRemoveComponent(*this, change, component_id);
	nox::World::Detail::NotifyRemovedEntities(*this, std::span(&change, 1u));
	nox::World::Detail::ApplyChange(*this, change);
}

void* nox::World::GetComponent(const nox::Entity entity, const nox::ComponentId component_id)noexcept
{
	return const_cast<void*>(std::as_const(*this).GetComponent(entity, component_id));
}

const void* nox::World::GetComponent(const nox::Entity entity, const nox::ComponentId component_id)const noexcept
{
	if (IsAlive(entity) == false)
	{
		return nullptr;
	}
	const nox::World::EntityRecord& record = entity_records_[entity.index];
	const Archetype& archetype = *archetypes_[nox::util::ToUnderlying(ArchetypeId{ record.archetype_id })];

	return archetype.GetComponentPtr(component_id, record.row);
}

nox::uint32 nox::World::GetArchetypeCount()const noexcept
{
	return static_cast<nox::uint32>(archetypes_.size());
}

std::span<const nox::ComponentId> nox::World::GetComponentIdList(const nox::uint32 archetype_index)const noexcept
{
	return archetypes_[archetype_index]->GetComponentIdList();
}

nox::detail::updater_graph::ArchetypeColumn nox::World::GetArchetypeColumn(const nox::uint32 archetype_index, const nox::ComponentId component_id)const noexcept
{
	const nox::World::Archetype& archetype = *archetypes_[archetype_index];
	const nox::uint32 column = archetype.FindColumn(component_id);
	NOX_ASSERT(column != kInvalidIndex, u8"Archetypeが持っていないComponentの列を取得しようとしました");
	return { .offset = archetype.GetColumnOffset(column), .size = archetype.GetColumnSize(column) };
}

nox::detail::updater_graph::ArchetypeRows nox::World::GetArchetypeRows(const nox::uint32 archetype_index)const noexcept
{
	const nox::World::Archetype& archetype = *archetypes_[archetype_index];
	return { .chunks = archetype.GetChunks(), .row_count = archetype.GetEntityCount(), .chunk_capacity = archetype.GetChunkCapacity() };
}
