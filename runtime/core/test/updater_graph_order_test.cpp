//	Copyright (c) 2023-2026 noxitro
//	SPDX-License-Identifier: MIT

///	@file	updater_graph_order_test.cpp
///	@brief	RunAfter / RunBefore による実行順と、宣言の誤りの検出の検証。
#include	"pch.h"
#include	"world_test_module.h"

namespace
{
	using nox::test::ModuleOf;

	struct Item final : public nox::Component<Item>
	{
		nox::int32 value;
	};

	std::vector<std::string_view> g_order;

	//	相手は前方宣言だけでよい
	struct SystemC;
	class LogicD;
	class ServiceE;

	///	@brief	型名の順では先頭だが、全ての後に動く
	struct SystemA final : public nox::EntitySystem<SystemA, nox::RunAfter<SystemC, LogicD>, nox::RunAfter<ServiceE>>
	{
		static void OnAdd(const Item&) { g_order.emplace_back("A.Add"); }
		static void OnUpdate(const Item&) { g_order.emplace_back("A"); }
		static void OnRemove(const Item&) { g_order.emplace_back("A.Remove"); }
	};

	struct SystemB final : public nox::EntitySystem<SystemB>
	{
		static void OnUpdate(const Item&) { g_order.emplace_back("B"); }
		static void OnRemove(const Item&) { g_order.emplace_back("B.Remove"); }
	};

	struct SystemC final : public nox::EntitySystem<SystemC>
	{
		static void OnAdd(const Item&) { g_order.emplace_back("C.Add"); }
		static void OnUpdate(const Item&) { g_order.emplace_back("C"); }
	};

	///	@brief	基底のオプションは全てのメソッドに、Registerのオプションはそのメソッドだけに掛かる
	class LogicD final : public nox::EntityLogic<LogicD, nox::RunBefore<SystemB>>
	{
		NOX_ECS_DECLARE_VERIFY(LogicD);
	private:
		void Early() { g_order.emplace_back("D.Early"); }
		void Late() { g_order.emplace_back("D.Late"); }
	public:
		static const nox::NodeDescriptor& GetNodeDescriptor()noexcept;
	};

	class ServiceE final : public nox::Service<ServiceE>
	{
		NOX_ECS_DECLARE_VERIFY(ServiceE);
	private:
		void Tick() { g_order.emplace_back("E"); }
	public:
		static constexpr PhaseUpdate kPhaseTick{ &ServiceE::Tick };
		static const nox::NodeDescriptor& GetNodeDescriptor()noexcept { return node_descriptor_v<Register<kPhaseTick, nox::RunBefore<LogicD>>>; }
	};

	const nox::NodeDescriptor& LogicD::GetNodeDescriptor()noexcept
	{
		return node_descriptor_v<
			Register<&LogicD::Late, Trigger::Update, nox::RunAfter<SystemC>>,
			Register<&LogicD::Early, Trigger::Update, nox::RunBefore<SystemC>>>;
	}

	struct CycleY;
	struct CycleX final : public nox::EntitySystem<CycleX, nox::RunAfter<CycleY>>
	{
		static void OnUpdate(const Item&) {}
	};
	struct CycleY final : public nox::EntitySystem<CycleY, nox::RunAfter<CycleX>>
	{
		static void OnUpdate(const Item&) {}
	};

	///	@brief	OnRemoveしか持たない
	struct RemoveOnly final : public nox::EntitySystem<RemoveOnly>
	{
		static void OnRemove(const Item&) {}
	};
	///	@brief	相手が後の段階にしかいないので、先に動く宣言は満たされている
	struct BeforeRemove final : public nox::EntitySystem<BeforeRemove, nox::RunBefore<RemoveOnly>>
	{
		static void OnUpdate(const Item&) {}
	};
	///	@brief	相手が後の段階にしかいないので、後に動くことはできない
	struct AfterRemove final : public nox::EntitySystem<AfterRemove, nox::RunAfter<RemoveOnly>>
	{
		static void OnUpdate(const Item&) {}
	};

	///	@brief	並べた型だけで実行順を組めるか
	template<class... Types>
	bool CanBuild()
	{
		nox::World world;
		nox::ServiceContainer services;
		const std::array<const nox::NodeDescriptor*, sizeof...(Types)> descriptors{ &Types::GetNodeDescriptor()... };
		nox::UpdaterGraph graph;
		graph.Add(descriptors);
		return graph.Build(world, services);
	}
}

///	@brief	RunAfter / RunBefore の順に並べ、決まらない所は型名の順にする。登録した順には左右されない。
TEST(UpdaterGraphOrder, FollowsDeclaredOrder)
{
	const auto run = []<class Module>(std::type_identity<Module>)
		{
			g_order.clear();
			nox::World world;
			world.Init<Module>();
			const nox::Entity entity = world.CreateEntity();
			world.AddComponent<Item>(entity);
			world.AddComponent<LogicD>(entity);
			world.Update();
			world.Delete(entity);
			return g_order;
		};

	const std::vector<std::string_view> expected{ "C.Add", "A.Add", "E", "D.Early", "C", "D.Late", "A", "B", "A.Remove", "B.Remove" };
	EXPECT_EQ(run(std::type_identity<ModuleOf<SystemA, SystemB, SystemC, LogicD, ServiceE>>{}), expected);
	EXPECT_EQ(run(std::type_identity<ModuleOf<ServiceE, LogicD, SystemC, SystemB, SystemA>>{}), expected);
}

///	@brief	順番が循環していたら失敗を返す。
TEST(UpdaterGraphOrder, BuildFailsOnCycle)
{
	EXPECT_FALSE((CanBuild<CycleX, CycleY>()));
}

///	@brief	相手を登録していなければ失敗を返す。
TEST(UpdaterGraphOrder, BuildFailsOnMissingTarget)
{
	EXPECT_FALSE((CanBuild<BeforeRemove>()));
	EXPECT_TRUE((CanBuild<SystemB>()));
}

///	@brief	段階の順番で既に満たされていれば通し、逆向きなら失敗を返す。
TEST(UpdaterGraphOrder, StageOrderCanSatisfyDeclaration)
{
	EXPECT_TRUE((CanBuild<BeforeRemove, RemoveOnly>()));
	EXPECT_FALSE((CanBuild<AfterRemove, RemoveOnly>()));
}
