//	Copyright (c) 2023-2026 noxitro
//	SPDX-License-Identifier: MIT

///	@file	world_system_test.cpp
///	@brief	EntitySystem / EntityLogic の実行と、EntityCommandsの反映の検証。
#include	"pch.h"
#include	"world_test_module.h"

namespace
{
	using nox::test::ModuleOf;

	struct Position final : public nox::Component<Position>
	{
		nox::int32 value;
	};

	struct Velocity final : public nox::Component<Velocity>
	{
		nox::int32 value;
	};

	struct Frozen final : public nox::Component<Frozen>
	{
	};

	///	@brief	別のentityを指すComponent
	struct Target final : public nox::Component<Target>
	{
		nox::Entity entity;
	};

	template<class T>
	T Make(const nox::int32 value)
	{
		T component;
		component.value = value;
		return component;
	}

	///	@brief	呼ばれた記録
	struct Event final
	{
		std::string_view name;
		nox::Entity entity;
		nox::int32 value;

		bool operator==(const Event&)const = default;
	};
	std::vector<Event> g_events;

	class Clock final : public nox::Service<Clock>
	{
		NOX_ECS_DECLARE_VERIFY(Clock);
	public:
		nox::int32 step = 1;
		nox::int32 call_count = 0;

		static const nox::NodeDescriptor& GetNodeDescriptor()noexcept { return node_descriptor_v<>; }
	};

	///	@brief	登録しないService
	class Missing final : public nox::Service<Missing>
	{
		NOX_ECS_DECLARE_VERIFY(Missing);
	public:
		static const nox::NodeDescriptor& GetNodeDescriptor()noexcept { return node_descriptor_v<>; }
	};

	///	@brief	メソッドはprivateに書ける
	class Movement final : public nox::EntitySystem<Movement, nox::ExcludeComponents<Frozen>>
	{
		NOX_ECS_DECLARE_VERIFY(Movement);
	private:
		static void OnUpdate(Position& position, const Velocity& velocity, Clock& clock, const Missing* const missing)
		{
			position.value += velocity.value * clock.step;
			++clock.call_count;
			EXPECT_EQ(missing, nullptr);
		}
	};

	///	@brief	マクロを書かなくても、publicなら動く
	struct Watch final : public nox::EntitySystem<Watch, nox::ExcludeComponents<Frozen>, nox::RequireComponents<Velocity>>
	{
		static void OnAdd(const nox::Entity entity, const Position& position) { g_events.emplace_back("Add", entity, position.value); }
		static void OnRemove(const nox::Entity entity, const Position& position) { g_events.emplace_back("Remove", entity, position.value); }
	};

	///	@brief	1 tickに1つずつ生成し、生成したものを次のtickで消す
	struct Spawner final : public nox::EntitySystem<Spawner, nox::RequireComponents<Velocity>>
	{
		static void OnUpdate(const nox::Entity entity, const Position& position, nox::EntityCommands& commands)
		{
			const nox::Entity child = commands.CreateEntity();
			commands.AddComponent(child, Make<Position>(position.value + 1));
			commands.AddComponent<Frozen>(child);
			Target target;
			target.entity = entity;
			commands.AddComponent(child, target);
		}
	};

	struct Reaper final : public nox::EntitySystem<Reaper>
	{
		static void OnUpdate(const nox::Entity entity, const Target&, nox::EntityCommands& commands) { commands.Delete(entity); }
	};

	struct Follow final : public nox::EntitySystem<Follow>
	{
		static void OnUpdate(const Target& target, Velocity& velocity, const nox::ComponentLookup<const Position> positions)
		{
			const Position* const position = positions.Find(target.entity);
			velocity.value = position != nullptr ? position->value : -1;
		}
	};

	class Counter final : public nox::EntityLogic<Counter, nox::RequireComponents<Position>>
	{
		NOX_ECS_DECLARE_VERIFY(Counter);
	public:
		nox::int32 count;
		nox::int32 moving_count;
	private:
		void Start(const nox::Entity entity, const Position& position)
		{
			g_events.emplace_back("Start", entity, count);
			count = position.value;
		}
		void Count(const Clock& clock) { count += clock.step; }
		void CountMoving(const Velocity&) { ++moving_count; }
		void Finish(const nox::Entity entity)const { g_events.emplace_back("Finish", entity, count); }
	public:
		static constexpr const nox::NodeDescriptor& GetNodeDescriptor()noexcept
		{
			return node_descriptor_v<
				Register<&Counter::Start, Trigger::Add>,
				Register<&Counter::Count, Trigger::Update>,
				Register<&Counter::CountMoving, Trigger::Update, nox::ExcludeComponents<Frozen>>,
				Register<&Counter::Finish, Trigger::Remove>
			>;
		}
	};

	///	@brief	状態を持たないロジック
	class Stateless final : public nox::EntityLogic<Stateless>
	{
		NOX_ECS_DECLARE_VERIFY(Stateless);
	private:
		void Update(Position& position)const { position.value += 100; }
	public:
		static constexpr const nox::NodeDescriptor& GetNodeDescriptor()noexcept
		{
			return node_descriptor_v<Register<&Stateless::Update, Trigger::Update>>;
		}
	};

	//	基底は大きさを増やさない
	struct CounterLayout final { nox::int32 count; nox::int32 moving_count; };
	static_assert(sizeof(Counter) == sizeof(CounterLayout));
	static_assert(std::is_empty_v<Stateless>);
	static_assert(std::is_empty_v<Movement>);
}

///	@brief	引数のComponentを全て持ち、除外の型を持たないentityだけが対象になる。Serviceは全ての行で同じものを受け取る。
TEST(WorldSystem, UpdateRunsForMatchingEntities)
{
	nox::World world;
	world.Init<ModuleOf<Movement, Clock>>();
	world.GetService<Clock>()->step = 2;

	const nox::Entity moving = world.CreateEntity();
	world.AddComponent(moving, Make<Position>(10));
	world.AddComponent(moving, Make<Velocity>(3));

	const nox::Entity frozen = world.CreateEntity();
	world.AddComponent(frozen, Make<Velocity>(3));
	world.AddComponent(frozen, Make<Position>(10));
	world.AddComponent<Frozen>(frozen);

	const nox::Entity still = world.CreateEntity();
	world.AddComponent(still, Make<Position>(10));

	world.Update();
	world.Update();
	EXPECT_EQ(world.GetComponent<Position>(moving)->value, 22);
	EXPECT_EQ(world.GetComponent<Position>(frozen)->value, 10);
	EXPECT_EQ(world.GetComponent<Position>(still)->value, 10);
	EXPECT_EQ(world.GetService<Clock>()->call_count, 2);

	//	動かし始めた後に増えた構成にも、次のtickから当たる
	world.RemoveComponent<Frozen>(frozen);
	world.Update();
	EXPECT_EQ(world.GetComponent<Position>(frozen)->value, 16);
}

///	@brief	複数のChunkにまたがる行を、1つずつ漏れなく処理する。
TEST(WorldSystem, UpdateVisitsEveryRow)
{
	static constexpr nox::int32 kCount = 5000;
	nox::World world;
	world.Init<ModuleOf<Movement, Clock>>();

	std::vector<nox::Entity> entities;
	for (nox::int32 i = 0; i < kCount; ++i)
	{
		const nox::Entity entity = world.CreateEntity();
		world.AddComponent(entity, Make<Position>(i));
		world.AddComponent(entity, Make<Velocity>(i));
		entities.emplace_back(entity);
	}
	world.Update();

	nox::int32 error_count = 0;
	for (nox::int32 i = 0; i < kCount; ++i)
	{
		error_count += world.GetComponent<Position>(entities[i])->value != i * 2;
	}
	EXPECT_EQ(error_count, 0);
	EXPECT_EQ(world.GetService<Clock>()->call_count, kCount);
}

///	@brief	OnAddはQueryに入った次のUpdateの初めに1度、OnRemoveはデータを消す前に1度呼ぶ。
TEST(WorldSystem, AddAndRemoveArePaired)
{
	g_events.clear();
	{
		nox::World world;
		world.Init<ModuleOf<Watch>>();

		const nox::Entity a = world.CreateEntity();
		world.AddComponent(a, Make<Velocity>(0));
		world.AddComponent(a, Make<Position>(1));
		const nox::Entity b = world.CreateEntity();
		world.AddComponent(b, Make<Position>(2));
		EXPECT_TRUE(g_events.empty());

		world.Update();
		world.Update();
		EXPECT_EQ(g_events, (std::vector<Event>{ { "Add", a, 1 } }));
		g_events.clear();

		//	除外の型を付けると出て、外すと入る
		world.AddComponent<Frozen>(a);
		EXPECT_EQ(g_events, (std::vector<Event>{ { "Remove", a, 1 } }));
		world.RemoveComponent<Frozen>(a);
		world.AddComponent(b, Make<Velocity>(0));
		world.Update();
		//	同じ段階の中は、行の順 (Archetypeに入った順) に呼ぶ
		EXPECT_EQ(g_events, (std::vector<Event>{ { "Remove", a, 1 }, { "Add", a, 1 }, { "Add", b, 2 } }));
		g_events.clear();

		//	tickをまたがずに外して付け直しても、対で呼ぶ
		world.RemoveComponent<Position>(a);
		world.AddComponent(a, Make<Position>(5));
		world.Update();
		EXPECT_EQ(g_events, (std::vector<Event>{ { "Remove", a, 1 }, { "Add", a, 5 } }));
		g_events.clear();

		//	Addを呼ぶ前に消えたentityには、Removeも呼ばない
		const nox::Entity c = world.CreateEntity();
		world.AddComponent(c, Make<Position>(3));
		world.AddComponent(c, Make<Velocity>(0));
		world.Delete(c);
		world.Delete(b);
		world.Update();
		EXPECT_EQ(g_events, (std::vector<Event>{ { "Remove", b, 2 } }));
		g_events.clear();
	}
	//	Worldの破棄では呼ばない
	EXPECT_TRUE(g_events.empty());
}

///	@brief	Updateの中で積んだ生成と破棄は、そのtickの最後にまとめて反映する。
TEST(WorldSystem, CommandsAreAppliedAtEndOfTick)
{
	nox::World world;
	world.Init<ModuleOf<Spawner, Reaper>>();
	const nox::Entity parent = world.CreateEntity();
	world.AddComponent(parent, Make<Position>(7));
	world.AddComponent(parent, Make<Velocity>(0));

	world.Update();
	const nox::Entity first{ .generation = 0u, .index = parent.index + 1u };
	ASSERT_TRUE(world.IsAlive(first));
	EXPECT_EQ(world.GetComponent<Position>(first)->value, 8);
	EXPECT_EQ(world.GetComponent<Target>(first)->entity, parent);
	EXPECT_NE(world.GetComponent<Frozen>(first), nullptr);
	EXPECT_EQ(world.GetComponent<Velocity>(first), nullptr);

	world.Update();
	EXPECT_FALSE(world.IsAlive(first));
	EXPECT_TRUE(world.IsAlive(nox::Entity{ .generation = 0u, .index = parent.index + 2u }));

	//	生成と破棄を繰り返しても、落ち着いた後は確保しない
	world.Update();
	world.Update();
	const nox::uint64 before = nox::memory::GetAllocationCounters().allocate_count;
	for (nox::int32 i = 0; i < 100; ++i)
	{
		world.Update();
	}
	EXPECT_EQ(nox::memory::GetAllocationCounters().allocate_count, before);
}

///	@brief	1回の反映の中の付け外しは、積んだ順に呼んだときと同じ中身になり、Remove / Addも対で呼ぶ。
TEST(WorldSystem, CommandsInOneTickBehaveLikeDirectCalls)
{
	g_events.clear();
	nox::World world;
	world.Init<ModuleOf<Watch>>();
	const nox::Entity entity = world.CreateEntity();
	world.AddComponent(entity, Make<Position>(1));
	world.AddComponent(entity, Make<Velocity>(1));
	world.Update();
	g_events.clear();

	nox::EntityCommands commands = world.GetEntityCommands();

	//	既に持っている型の追加は無視する
	commands.AddComponent(entity, Make<Position>(50));
	world.Update();
	EXPECT_EQ(world.GetComponent<Position>(entity)->value, 1);
	EXPECT_TRUE(g_events.empty());

	//	付け直すと、後に積んだ値になる。値を渡さなければ0に戻る
	commands.RemoveComponent<Position>(entity);
	commands.AddComponent(entity, Make<Position>(2));
	commands.RemoveComponent<Velocity>(entity);
	commands.AddComponent<Velocity>(entity);
	world.Update();
	EXPECT_EQ(world.GetComponent<Position>(entity)->value, 2);
	EXPECT_EQ(world.GetComponent<Velocity>(entity)->value, 0);
	world.Update();
	EXPECT_EQ(g_events, (std::vector<Event>{ { "Remove", entity, 1 }, { "Add", entity, 2 } }));
	g_events.clear();

	//	付けてすぐ外した型は残らない。破棄の後に積んだものは捨てる
	const nox::Entity created = commands.CreateEntity();
	EXPECT_FALSE(world.IsAlive(created));
	commands.AddComponent(created, Make<Position>(3));
	commands.RemoveComponent<Position>(created);
	commands.AddComponent<Frozen>(created);
	commands.Delete(entity);
	commands.AddComponent<Frozen>(entity);
	world.Update();
	EXPECT_TRUE(world.IsAlive(created));
	EXPECT_EQ(world.GetComponent<Position>(created), nullptr);
	EXPECT_NE(world.GetComponent<Frozen>(created), nullptr);
	EXPECT_FALSE(world.IsAlive(entity));
	EXPECT_EQ(g_events, (std::vector<Event>{ { "Remove", entity, 2 } }));
}

///	@brief	ComponentLookupは、ほかのentityのComponentを読む。生きていなければnullptrを返す。
TEST(WorldSystem, LookupReadsOtherEntities)
{
	nox::World world;
	world.Init<ModuleOf<Follow>>();
	const nox::Entity leader = world.CreateEntity();
	world.AddComponent(leader, Make<Position>(42));
	const nox::Entity follower = world.CreateEntity();
	world.AddComponent<Velocity>(follower);
	world.AddComponent<Target>(follower)->entity = leader;

	world.Update();
	EXPECT_EQ(world.GetComponent<Velocity>(follower)->value, 42);
	world.Delete(leader);
	world.Update();
	EXPECT_EQ(world.GetComponent<Velocity>(follower)->value, -1);
}

///	@brief	EntityLogicはComponentと同じように付け外しでき、entityごとに状態を持つ。
TEST(WorldLogic, StateIsPerEntity)
{
	g_events.clear();
	nox::World world;
	world.Init<ModuleOf<Counter, Clock>>();

	const nox::Entity a = world.CreateEntity();
	world.AddComponent(a, Make<Position>(10));
	world.AddComponent<Counter>(a);
	const nox::Entity b = world.CreateEntity();
	world.AddComponent(b, Make<Position>(20));
	world.AddComponent(b, Make<Velocity>(0));
	world.AddComponent<Counter>(b);
	//	必須のComponentが無い間は動かない
	const nox::Entity c = world.CreateEntity();
	world.AddComponent<Counter>(c);

	world.Update();
	world.Update();
	EXPECT_EQ(g_events, (std::vector<Event>{ { "Start", a, 0 }, { "Start", b, 0 } }));
	EXPECT_EQ(world.GetComponent<Counter>(a)->count, 12);
	EXPECT_EQ(world.GetComponent<Counter>(a)->moving_count, 0);
	EXPECT_EQ(world.GetComponent<Counter>(b)->count, 22);
	EXPECT_EQ(world.GetComponent<Counter>(b)->moving_count, 2);
	EXPECT_EQ(world.GetComponent<Counter>(c)->count, 0);
	g_events.clear();

	//	メソッドのオプションは、そのメソッドだけに掛かる
	world.AddComponent<Frozen>(b);
	world.Update();
	EXPECT_EQ(world.GetComponent<Counter>(b)->count, 23);
	EXPECT_EQ(world.GetComponent<Counter>(b)->moving_count, 2);
	EXPECT_TRUE(g_events.empty());

	//	外すと、状態を消す前にRemoveを呼ぶ。付け直した状態は0から始まる
	world.RemoveComponent<Counter>(a);
	world.AddComponent<Counter>(a);
	world.Update();
	EXPECT_EQ(g_events, (std::vector<Event>{ { "Finish", a, 13 }, { "Start", a, 0 } }));
	EXPECT_EQ(world.GetComponent<Counter>(a)->count, 11);
}

///	@brief	状態を持たないロジックは、付いているentityだけで動く。
TEST(WorldLogic, StatelessLogicIsTag)
{
	nox::World world;
	world.Init<ModuleOf<Stateless>>();
	const nox::Entity a = world.CreateEntity();
	world.AddComponent(a, Make<Position>(1));
	world.AddComponent<Stateless>(a);
	const nox::Entity b = world.CreateEntity();
	world.AddComponent(b, Make<Position>(2));

	world.Update();
	EXPECT_EQ(world.GetComponent<Position>(a)->value, 101);
	EXPECT_EQ(world.GetComponent<Position>(b)->value, 2);
}

///	@brief	毎tickの実行はヒープを確保しない。
TEST(WorldSystem, UpdateDoesNotAllocate)
{
	nox::World world;
	world.Init<ModuleOf<Movement, Clock, Watch, Counter, Stateless, Follow>>();
	for (nox::int32 i = 0; i < 1000; ++i)
	{
		const nox::Entity entity = world.CreateEntity();
		world.AddComponent(entity, Make<Position>(i));
		world.AddComponent(entity, Make<Velocity>(1));
		if (i % 2 == 0)
		{
			world.AddComponent<Counter>(entity);
		}
	}
	world.Update();

	const nox::uint64 before = nox::memory::GetAllocationCounters().allocate_count;
	for (nox::int32 i = 0; i < 20; ++i)
	{
		world.Update();
	}
	EXPECT_EQ(nox::memory::GetAllocationCounters().allocate_count, before);
}
