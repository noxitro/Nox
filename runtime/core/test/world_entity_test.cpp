//	Copyright (c) 2023-2026 noxitro
//	SPDX-License-Identifier: MIT

///	@file	world_entity_test.cpp
///	@brief	nox::World のentityの生成・破棄と、Componentの追加・削除の検証。
#include	"pch.h"

namespace
{
	struct Position final : public nox::Component<Position>
	{
		nox::float32 x;
		nox::float32 y;
	};

	struct alignas(16) Wide final : public nox::Component<Wide>
	{
		std::array<nox::uint32, 4> values;
	};

	struct Small final : public nox::Component<Small>
	{
		nox::uint8 value;
	};

	struct Tag final : public nox::Component<Tag>
	{
	};

	///	@brief	数学の型を持つComponent
	struct Transform final : public nox::Component<Transform>
	{
		nox::Position position;
		nox::Vec3 scale;
		nox::Quat rotation;
		nox::Mat4 matrix;
	};

	static_assert(std::is_empty_v<Tag>);
	static_assert(sizeof(Position) == sizeof(nox::float32) * 2);

	Position MakePosition(const nox::float32 x, const nox::float32 y)
	{
		Position position;
		position.x = x;
		position.y = y;
		return position;
	}
}

///	@brief	追加したComponentは0で埋まり、ほかのComponentを付け外ししても中身を引き継ぐ。
TEST(WorldEntity, ComponentsSurviveStructuralChange)
{
	nox::World world;
	const nox::Entity entity = world.CreateEntity();
	EXPECT_TRUE(world.IsAlive(entity));
	EXPECT_EQ(world.GetComponent<Position>(entity), nullptr);

	Position* const position = world.AddComponent<Position>(entity);
	ASSERT_NE(position, nullptr);
	EXPECT_EQ(position->x, 0.0f);
	EXPECT_EQ(position->y, 0.0f);
	*position = MakePosition(1.0f, 2.0f);

	Small small;
	small.value = 7u;
	world.AddComponent(entity, small);
	Wide* const wide = world.AddComponent<Wide>(entity);
	ASSERT_NE(wide, nullptr);
	EXPECT_EQ(reinterpret_cast<std::uintptr_t>(wide) % alignof(Wide), 0u);
	EXPECT_EQ(wide->values, (std::array<nox::uint32, 4>{}));

	world.RemoveComponent<Wide>(entity);
	EXPECT_EQ(world.GetComponent<Wide>(entity), nullptr);
	EXPECT_EQ(world.GetComponent<Position>(entity)->x, 1.0f);
	EXPECT_EQ(world.GetComponent<Position>(entity)->y, 2.0f);
	EXPECT_EQ(world.GetComponent<Small>(entity)->value, 7u);
}

///	@brief	数学の型を持つComponentも、渡した値のまま移る。
TEST(WorldEntity, MathTypesSurviveStructuralChange)
{
	Transform transform;
	transform.position = nox::Position(1.0, 2.0, 3.0);
	transform.scale = nox::Vec3(4.0f, 5.0f, 6.0f);
	transform.rotation = nox::Quat(0.1f, 0.2f, 0.3f, 0.4f);
	transform.matrix = nox::Mat4() * 2.0f;

	nox::World world;
	const nox::Entity entity = world.CreateEntity();
	world.AddComponent(entity, transform);
	world.AddComponent<Tag>(entity);
	world.AddComponent<Small>(entity);

	const Transform& moved = *world.GetComponent<Transform>(entity);
	EXPECT_EQ(moved.position.z, 3.0);
	EXPECT_TRUE(moved.scale == transform.scale);
	EXPECT_TRUE(moved.rotation == transform.rotation);
	EXPECT_TRUE(moved.matrix == transform.matrix);
}

///	@brief	既に持っている型の追加は何もしない。付け直したComponentは0に戻る。
TEST(WorldEntity, AddTwiceIsIgnored)
{
	nox::World world;
	const nox::Entity entity = world.CreateEntity();
	world.AddComponent(entity, MakePosition(3.0f, 4.0f));
	EXPECT_EQ(world.AddComponent<Position>(entity), nullptr);
	EXPECT_EQ(world.GetComponent<Position>(entity)->x, 3.0f);

	world.RemoveComponent<Position>(entity);
	world.RemoveComponent<Position>(entity);
	EXPECT_EQ(world.AddComponent<Position>(entity)->x, 0.0f);
}

///	@brief	破棄したentityの古いハンドルは、番号が使い回されても生きているものとして扱わない。
TEST(WorldEntity, StaleHandleIsNotAlive)
{
	nox::World world;
	const nox::Entity old_entity = world.CreateEntity();
	world.AddComponent(old_entity, MakePosition(1.0f, 1.0f));
	world.Delete(old_entity);
	EXPECT_FALSE(world.IsAlive(old_entity));
	EXPECT_EQ(world.GetComponent<Position>(old_entity), nullptr);
	EXPECT_EQ(world.AddComponent<Position>(old_entity), nullptr);

	const nox::Entity new_entity = world.CreateEntity();
	EXPECT_EQ(new_entity.index, old_entity.index);
	EXPECT_NE(new_entity, old_entity);
	EXPECT_EQ(world.GetComponent<Position>(new_entity), nullptr);
	world.Delete(old_entity);
	EXPECT_TRUE(world.IsAlive(new_entity));

	EXPECT_FALSE(world.IsAlive(nox::Entity{ .generation = 0u, .index = 12345u }));
}

///	@brief	複数のChunkにまたがる数でも、途中の行を消した後に、残りのentityが自分の値を指し続ける。
TEST(WorldEntity, RowsStayConsistentAcrossChunks)
{
	static constexpr nox::uint32 kCount = 3000u;
	nox::World world;
	std::vector<nox::Entity> entities;
	for (nox::uint32 i = 0u; i < kCount; ++i)
	{
		const nox::Entity entity = world.CreateEntity();
		world.AddComponent(entity, MakePosition(static_cast<nox::float32>(i), 0.0f));
		world.AddComponent<Wide>(entity)->values[3] = i;
		if (i % 2u == 0u)
		{
			//	値の無い型を付けても、隣の列やentityの並びを壊さない
			EXPECT_NE(world.AddComponent<Tag>(entity), nullptr);
		}
		entities.emplace_back(entity);
	}

	for (nox::uint32 i = 0u; i < kCount; ++i)
	{
		if (i % 3u == 0u)
		{
			world.Delete(entities[i]);
		}
		else if (i % 5u == 0u)
		{
			world.RemoveComponent<Wide>(entities[i]);
		}
	}

	nox::uint32 error_count = 0u;
	for (nox::uint32 i = 0u; i < kCount; ++i)
	{
		const Position* const position = world.GetComponent<Position>(entities[i]);
		const Wide* const wide = world.GetComponent<Wide>(entities[i]);
		const bool is_alive = i % 3u != 0u;
		const bool has_wide = is_alive && i % 5u != 0u;
		error_count += is_alive != (position != nullptr);
		error_count += has_wide != (wide != nullptr);
		error_count += (is_alive && i % 2u == 0u) != (world.GetComponent<Tag>(entities[i]) != nullptr);
		error_count += position != nullptr && position->x != static_cast<nox::float32>(i);
		error_count += wide != nullptr && wide->values[3] != i;
	}
	EXPECT_EQ(error_count, 0u);
}

///	@brief	構成が落ち着いた後の付け外しは、ヒープを確保しない。
TEST(WorldEntity, RepeatedStructuralChangeDoesNotAllocate)
{
	nox::World world;
	const auto cycle = [&world]()
		{
			const nox::Entity entity = world.CreateEntity();
			world.AddComponent<Position>(entity);
			world.AddComponent<Tag>(entity);
			world.RemoveComponent<Position>(entity);
			world.Delete(entity);
		};
	cycle();

	const nox::uint64 before = nox::memory::GetAllocationCounters().allocate_count;
	for (nox::int32 i = 0; i < 100; ++i)
	{
		cycle();
	}
	EXPECT_EQ(nox::memory::GetAllocationCounters().allocate_count, before);
}
