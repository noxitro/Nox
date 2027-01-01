//	Copyright (c) 2023-2026 noxitro
//	SPDX-License-Identifier: MIT

///	@file	bench_world.cpp
///	@brief	ECS (World / EntitySystem / EntityLogic / EntityCommands) のベンチマーク
///	@details	ここの型はこのファイルだけのもので、リフレクション生成を通さない。
///				実行は本番と同じnox::World::Update() を通すので、段階の切り替えと反映の確認の費用も含む。

#include	"pch.h"
#include	"bench.h"

namespace nox::bench::world
{
	struct Position final : public nox::Component<Position> { nox::float32 x; nox::float32 y; nox::float32 z; };
	struct Velocity final : public nox::Component<Velocity> { nox::float32 x; nox::float32 y; nox::float32 z; };
	/// @brief 生成して、次のtickで消すentityの印
	struct Bullet final : public nox::Component<Bullet> {};

	//	Archetypeを割るためだけのタグ
	struct Tag0 final : public nox::Component<Tag0> {};
	struct Tag1 final : public nox::Component<Tag1> {};
	struct Tag2 final : public nox::Component<Tag2> {};
	struct Tag3 final : public nox::Component<Tag3> {};

	static constexpr nox::uint32 kIterateCount = 10000u;
	static constexpr nox::uint32 kSpawnCount = 1024u;

	inline void Move(nox::bench::world::Position& position, const nox::bench::world::Velocity& velocity)noexcept
	{
		position.x += velocity.x;
		position.y += velocity.y;
		position.z += velocity.z;
	}

	struct MoveSystem final : public nox::EntitySystem<MoveSystem>
	{
		static void OnUpdate(nox::bench::world::Position& position, const nox::bench::world::Velocity& velocity) { Move(position, velocity); }
	};

	class MoveLogic final : public nox::EntityLogic<MoveLogic>
	{
	private:
		nox::uint32 count_;
		void Update(nox::bench::world::Position& position, const nox::bench::world::Velocity& velocity)
		{
			Move(position, velocity);
			++count_;
		}
	public:
		static constexpr const nox::NodeDescriptor& GetNodeDescriptor()noexcept
		{
			return node_descriptor_v<Register<&MoveLogic::Update, Trigger::Update>>;
		}
	};

	struct DespawnSystem final : public nox::EntitySystem<DespawnSystem, nox::RequireComponents<Bullet>>
	{
		static void OnUpdate(const nox::Entity entity, const nox::bench::world::Position&, nox::EntityCommands& commands) { commands.Delete(entity); }
	};

	/// @brief 並べた型だけを登録するmodule
	template<class... Types>
	class ModuleOf final : public nox::EngineModule
	{
		NOX_DECLARE_OBJECT(ModuleOf, nox::EngineModule);
	public:
		void Register(nox::WorldRegistery& registery)const override
		{
			(registery.Register<Types>(), ...);
		}
	};
}

namespace
{
	using nox::bench::world::Position;
	using nox::bench::world::Velocity;

	/// @brief {Position, Velocity} を kIterateCount 体作る
	/// @details tag_bit_count 本のタグで 2^tag_bit_count 個の Archetype へ割る
	void PopulateMovers(nox::World& world, const nox::uint32 tag_bit_count, nox::Entity* const out_entities)
	{
		for (nox::uint32 index = 0u; index < nox::bench::world::kIterateCount; ++index)
		{
			const nox::Entity entity = world.CreateEntity();
			world.AddComponent<Position>(entity)->x = static_cast<nox::float32>(index % 97u) * 0.01f;
			world.AddComponent<Velocity>(entity)->x = 0.001f;

			const nox::uint32 tags = index & ((1u << tag_bit_count) - 1u);
			if ((tags & 1u) != 0u) { world.AddComponent<nox::bench::world::Tag0>(entity); }
			if ((tags & 2u) != 0u) { world.AddComponent<nox::bench::world::Tag1>(entity); }
			if ((tags & 4u) != 0u) { world.AddComponent<nox::bench::world::Tag2>(entity); }
			if ((tags & 8u) != 0u) { world.AddComponent<nox::bench::world::Tag3>(entity); }

			if (out_entities != nullptr)
			{
				out_entities[index] = entity;
			}
		}
	}

	void RunUpdate(nox::bench::State& state, nox::World& world)
	{
		state.SetItemsPerOp(nox::bench::world::kIterateCount);
		state.Run([&world](const nox::uint64 op_count)
			{
				for (nox::uint64 op = 0u; op < op_count; ++op)
				{
					world.Update();
				}
			});
	}

	/// @brief 比較用: 同じ計算を、ただの配列の上で行う
	void BenchArrayBaseline10k(nox::bench::State& state)
	{
		nox::Vector<Position> positions(nox::bench::world::kIterateCount);
		nox::Vector<Velocity> velocities(nox::bench::world::kIterateCount);
		state.SetItemsPerOp(nox::bench::world::kIterateCount);
		state.Run([&positions, &velocities](const nox::uint64 op_count)
			{
				for (nox::uint64 op = 0u; op < op_count; ++op)
				{
					Position* const position = positions.data();
					const Velocity* const velocity = velocities.data();
					for (nox::uint32 index = 0u; index < nox::bench::world::kIterateCount; ++index)
					{
						nox::bench::world::Move(position[index], velocity[index]);
					}
					nox::bench::ClobberMemory();
				}
			});
		nox::bench::DoNotOptimize(positions[0]);
	}

	void BenchQueryIterate10k(nox::bench::State& state)
	{
		nox::World world;
		world.Init<nox::bench::world::ModuleOf<nox::bench::world::MoveSystem>>();
		PopulateMovers(world, 0u, nullptr);
		RunUpdate(state, world);
	}

	void BenchQueryIterateFrag16(nox::bench::State& state)
	{
		nox::World world;
		world.Init<nox::bench::world::ModuleOf<nox::bench::world::MoveSystem>>();
		PopulateMovers(world, 4u, nullptr);
		RunUpdate(state, world);
	}

	void BenchLogicIterate10k(nox::bench::State& state)
	{
		nox::World world;
		world.Init<nox::bench::world::ModuleOf<nox::bench::world::MoveLogic>>();
		nox::Vector<nox::Entity> entities(nox::bench::world::kIterateCount);
		PopulateMovers(world, 0u, entities.data());
		for (const nox::Entity entity : entities)
		{
			world.AddComponent<nox::bench::world::MoveLogic>(entity);
		}
		RunUpdate(state, world);
	}

	void BenchGetComponentRandom10k(nox::bench::State& state)
	{
		nox::World world;
		nox::Vector<nox::Entity> entities(nox::bench::world::kIterateCount);
		PopulateMovers(world, 4u, entities.data());

		//	キャッシュに載っている順番で引かないように、決まった乱数で混ぜる
		nox::uint32 random = 2463534242u;
		for (std::size_t index = entities.size() - 1u; index > 0u; --index)
		{
			random ^= random << 13u;
			random ^= random >> 17u;
			random ^= random << 5u;
			std::swap(entities[index], entities[random % (index + 1u)]);
		}

		state.SetItemsPerOp(entities.size());
		state.Run([&world, &entities](const nox::uint64 op_count)
			{
				for (nox::uint64 op = 0u; op < op_count; ++op)
				{
					nox::float32 sum = 0.0f;
					for (const nox::Entity entity : entities)
					{
						sum += std::as_const(world).GetComponent<Position>(entity)->x;
					}
					nox::bench::DoNotOptimize(sum);
				}
			});
	}

	void BenchSpawnDespawn1k(nox::bench::State& state)
	{
		nox::World world;
		nox::Vector<nox::Entity> entities(nox::bench::world::kSpawnCount);
		state.SetItemsPerOp(entities.size());
		state.Run([&world, &entities](const nox::uint64 op_count)
			{
				for (nox::uint64 op = 0u; op < op_count; ++op)
				{
					for (nox::Entity& entity : entities)
					{
						entity = world.CreateEntity();
						world.AddComponent<Position>(entity);
						world.AddComponent<Velocity>(entity);
					}
					for (const nox::Entity entity : entities)
					{
						world.Delete(entity);
					}
				}
			});
	}

	void BenchDeferredSpawn1k(nox::bench::State& state)
	{
		nox::World world;
		world.Init<nox::bench::world::ModuleOf<nox::bench::world::DespawnSystem>>();
		state.SetItemsPerOp(nox::bench::world::kSpawnCount);
		state.Run([&world](const nox::uint64 op_count)
			{
				Position position;
				position.x = 1.0f;
				position.y = 2.0f;
				position.z = 3.0f;
				for (nox::uint64 op = 0u; op < op_count; ++op)
				{
					nox::EntityCommands commands = world.GetEntityCommands();
					for (nox::uint32 index = 0u; index < nox::bench::world::kSpawnCount; ++index)
					{
						const nox::Entity entity = commands.CreateEntity();
						commands.AddComponent(entity, position);
						commands.AddComponent<Velocity>(entity);
						commands.AddComponent<nox::bench::world::Bullet>(entity);
					}
					//	前のopで生成したentityの破棄が積まれ、今回の生成と一緒に反映される
					world.Update();
				}
			});
	}
}

std::span<const nox::bench::Definition> nox::bench::GetWorldBenchmarks()noexcept
{
	static constexpr std::array<nox::bench::Definition, 7> kDefinitions{ {
		{ .name = "ecs/array_baseline/10k", .title = "比較用: 列挙と同じ計算を、ただの配列で行う (1 万要素)", .per = "entity", .alloc_budget = 0, .function = &BenchArrayBaseline10k },
		{ .name = "ecs/query_iterate/10k", .title = "EntitySystem で 1 万体を列挙 (Archetype 1 個)", .per = "entity", .alloc_budget = 0, .function = &BenchQueryIterate10k },
		{ .name = "ecs/query_iterate_frag16/10k", .title = "EntitySystem で 1 万体を列挙 (Archetype 16 個に分散)", .per = "entity", .alloc_budget = 0, .function = &BenchQueryIterateFrag16 },
		{ .name = "ecs/logic_iterate/10k", .title = "EntityLogic で 1 万体を列挙 (状態あり)", .per = "entity", .alloc_budget = 0, .function = &BenchLogicIterate10k },
		{ .name = "ecs/get_component_random/10k", .title = "GetComponent のランダムアクセス (1 万体)", .per = "lookup", .alloc_budget = 0, .function = &BenchGetComponentRandom10k },
		{ .name = "ecs/spawn_despawn/1k", .title = "即時 API で生成 + 2 コンポーネント追加 + 破棄 (1024 体)", .per = "entity", .alloc_budget = 0, .function = &BenchSpawnDespawn1k },
		{ .name = "ecs/deferred_spawn/1k", .title = "EntityCommands で生成 + 3 コンポーネント追加 → 次の tick で破棄 (1024 体)", .per = "entity", .alloc_budget = 0, .function = &BenchDeferredSpawn1k },
	} };
	return kDefinitions;
}
