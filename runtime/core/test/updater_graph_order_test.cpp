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

	///	@brief	型名の順では後だが、先に初期化する
	class ServiceZ final : public nox::Service<ServiceZ>
	{
		NOX_ECS_DECLARE_VERIFY(ServiceZ);
	private:
		void Init() {}
		void Terminate() {}
	public:
		static constexpr PhaseInit kInit{ &ServiceZ::Init };
		static constexpr PhaseTerminate kTerminate{ &ServiceZ::Terminate };
		static const nox::NodeDescriptor& GetNodeDescriptor()noexcept { return node_descriptor_v<Register<kInit>, Register<kTerminate>>; }
	};
	class ServiceY final : public nox::Service<ServiceY>
	{
		NOX_ECS_DECLARE_VERIFY(ServiceY);
	private:
		void Init(ServiceZ&) {}
		void Terminate() {}
	public:
		static constexpr PhaseInit kInit{ &ServiceY::Init };
		static constexpr PhaseTerminate kTerminate{ &ServiceY::Terminate };
		static const nox::NodeDescriptor& GetNodeDescriptor()noexcept { return node_descriptor_v<Register<kInit>, Register<kTerminate>>; }
	};

	///	@brief	名前の取り出しの検証用
	template<class T>
	struct MethodNames final
	{
		void Member(const T&)const noexcept {}
		static void Static(T, void(*)(T)) {}
	};
	static_assert(nox::detail::updater_graph::GetMethodName<&SystemA::OnAdd>() == "OnAdd");
	static_assert(nox::detail::updater_graph::GetMethodName<&MethodNames<std::vector<nox::Entity>>::Member>() == "Member");
	static_assert(nox::detail::updater_graph::GetMethodName<&MethodNames<std::vector<nox::Entity>>::Static>() == "Static");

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

#if NOX_DEVELOP
///	@brief	グラフのノードは実行する順に並び、宣言した前後の関係だけが辺になる。列は段階をまたいで増える。
TEST(UpdaterGraphOrder, CollectsDeclaredOrderAsGraph)
{
	using Stage = nox::UpdaterGraph::Stage;

	nox::World world;
	world.Init<ModuleOf<SystemA, SystemB, SystemC, LogicD, ServiceE>>();
	const nox::UpdaterGraph::OrderGraph graph = world.CollectOrderGraph();

	const auto to_tuple = [](const nox::UpdaterGraph::OrderGraph::Node& node) { return std::tuple{ node.type, node.method_name, node.stage, node.layer }; };
	const std::vector<std::tuple<const nox::reflection::Type*, std::string_view, Stage, nox::uint32>> expected_nodes{
		{ &nox::reflection::Typeof<SystemC>(), "OnAdd", Stage::Add, 0u },
		{ &nox::reflection::Typeof<SystemA>(), "OnAdd", Stage::Add, 1u },
		{ &nox::reflection::Typeof<ServiceE>(), "Tick", Stage::Update, 2u },
		{ &nox::reflection::Typeof<LogicD>(), "Early", Stage::Update, 3u },
		{ &nox::reflection::Typeof<SystemC>(), "OnUpdate", Stage::Update, 4u },
		{ &nox::reflection::Typeof<LogicD>(), "Late", Stage::Update, 5u },
		{ &nox::reflection::Typeof<SystemA>(), "OnUpdate", Stage::Update, 6u },
		{ &nox::reflection::Typeof<SystemB>(), "OnUpdate", Stage::Update, 6u },
		{ &nox::reflection::Typeof<SystemA>(), "OnRemove", Stage::Remove, 7u },
		{ &nox::reflection::Typeof<SystemB>(), "OnRemove", Stage::Remove, 7u },
	};
	EXPECT_TRUE(std::ranges::equal(graph.nodes, expected_nodes, {}, to_tuple));

	std::vector<std::pair<nox::uint32, nox::uint32>> edges;
	for (const nox::UpdaterGraph::OrderGraph::Edge& edge : graph.edges)
	{
		edges.emplace_back(edge.from, edge.to);
	}
	std::ranges::sort(edges);
	const std::vector<std::pair<nox::uint32, nox::uint32>> expected_edges{ { 0u, 1u }, { 2u, 3u }, { 2u, 5u }, { 2u, 6u }, { 3u, 4u }, { 3u, 6u }, { 3u, 7u }, { 4u, 5u }, { 4u, 6u }, { 5u, 6u }, { 5u, 7u } };
	EXPECT_EQ(edges, expected_edges);
}

///	@brief	Initは引数で受け取るServiceから、Terminateはその逆向きに辺を張る。
TEST(UpdaterGraphOrder, CollectsServiceLifetimeAsGraph)
{
	using Stage = nox::UpdaterGraph::Stage;

	nox::World world;
	world.Init<ModuleOf<ServiceY, ServiceZ>>();
	const nox::UpdaterGraph::OrderGraph graph = world.CollectOrderGraph();

	const std::array<std::tuple<const nox::reflection::Type*, Stage, nox::uint32>, 4> expected_nodes{ {
		{ &nox::reflection::Typeof<ServiceZ>(), Stage::Init, 0u },
		{ &nox::reflection::Typeof<ServiceY>(), Stage::Init, 1u },
		{ &nox::reflection::Typeof<ServiceY>(), Stage::Terminate, 2u },
		{ &nox::reflection::Typeof<ServiceZ>(), Stage::Terminate, 3u },
	} };
	EXPECT_TRUE(std::ranges::equal(graph.nodes, expected_nodes, {}, [](const nox::UpdaterGraph::OrderGraph::Node& node) { return std::tuple{ node.type, node.stage, node.layer }; }));

	ASSERT_EQ(graph.edges.size(), 2u);
	EXPECT_EQ((std::pair{ graph.edges[0].from, graph.edges[0].to }), (std::pair{ 0u, 1u }));
	EXPECT_EQ((std::pair{ graph.edges[1].from, graph.edges[1].to }), (std::pair{ 2u, 3u }));
}
#endif // NOX_DEVELOP
