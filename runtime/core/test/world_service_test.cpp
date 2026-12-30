//	Copyright (c) 2023-2026 noxitro
//	SPDX-License-Identifier: MIT

///	@file	world_service_test.cpp
///	@brief	nox::World がServiceを生成し、Init / Update / Terminate を決まった順に呼ぶことの検証。
#include	"pch.h"

namespace
{
	///	@brief	呼ばれた順の記録
	std::vector<std::string_view> g_calls;

	///	@brief	型名の順では最後になるが、ほかのServiceのInitが引数で受け取る
	class ZBase final : public nox::Service<ZBase>
	{
		NOX_ECS_DECLARE_VERIFY(ZBase);
	public:
		~ZBase() { g_calls.emplace_back("~ZBase"); }

		nox::int32 value = 0;
	private:
		void Init() { g_calls.emplace_back("ZBase::Init"); value = 1; }
		void Terminate() { g_calls.emplace_back("ZBase::Terminate"); }
	public:
		static constexpr PhaseInit kPhaseInit{ &ZBase::Init };
		static constexpr PhaseTerminate kPhaseTerminate{ &ZBase::Terminate };

		static const nox::NodeDescriptor& GetNodeDescriptor()noexcept
		{
			return node_descriptor_v<Register<kPhaseInit>, Register<kPhaseTerminate>>;
		}
	};

	///	@brief	登録しないService
	class Missing final : public nox::Service<Missing>
	{
		NOX_ECS_DECLARE_VERIFY(Missing);
	public:
		static const nox::NodeDescriptor& GetNodeDescriptor()noexcept { return node_descriptor_v<>; }
	};

	class AUser final : public nox::Service<AUser>
	{
		NOX_ECS_DECLARE_VERIFY(AUser);
	public:
		~AUser() { g_calls.emplace_back("~AUser"); }

		nox::int32 update_count = 0;
		nox::int32 base_value = 0;
		bool is_missing_null = false;
		const nox::World* world = nullptr;
	private:
		void Init(const ZBase& base) { g_calls.emplace_back("AUser::Init"); base_value = base.value; }
		void UpdateB(ZBase& base) { ++base.value; }
		void UpdateA(nox::World& in_world, const Missing* missing, const ZBase& base)
		{
			++update_count;
			world = &in_world;
			is_missing_null = missing == nullptr;
			//	同じ型の中はメソッド名の順なので、UpdateB が足すより前の値が見える
			base_value = base.value;
		}
		void Terminate() { g_calls.emplace_back("AUser::Terminate"); }
	public:
		static constexpr PhaseInit kPhaseInit{ &AUser::Init };
		static constexpr PhaseUpdate kPhaseUpdateA{ &AUser::UpdateA };
		static constexpr PhaseUpdate kPhaseUpdateB{ &AUser::UpdateB };
		static constexpr PhaseTerminate kPhaseTerminate{ &AUser::Terminate };

		static const nox::NodeDescriptor& GetNodeDescriptor()noexcept
		{
			return node_descriptor_v<Register<kPhaseUpdateB>, Register<kPhaseTerminate>, Register<kPhaseUpdateA>, Register<kPhaseInit>>;
		}
	};

	class TestModule final : public nox::EngineModule
	{
		NOX_DECLARE_OBJECT(TestModule, nox::EngineModule);
	public:
		void Register(nox::WorldRegistery& registery)const override
		{
			registery.Register<AUser, ZBase>();
		}
	};

	///	@brief	Initの引数が互いを指している
	class CycleB;
	class CycleA final : public nox::Service<CycleA>
	{
		NOX_ECS_DECLARE_VERIFY(CycleA);
	private:
		void Init(CycleB&) {}
	public:
		static constexpr PhaseInit kPhaseInit{ &CycleA::Init };
		static const nox::NodeDescriptor& GetNodeDescriptor()noexcept;
	};

	class CycleB final : public nox::Service<CycleB>
	{
		NOX_ECS_DECLARE_VERIFY(CycleB);
	private:
		void Init(CycleA&) {}
	public:
		static constexpr PhaseInit kPhaseInit{ &CycleB::Init };
		static const nox::NodeDescriptor& GetNodeDescriptor()noexcept;
	};

	const nox::NodeDescriptor& CycleA::GetNodeDescriptor()noexcept { return node_descriptor_v<Register<kPhaseInit>>; }
	const nox::NodeDescriptor& CycleB::GetNodeDescriptor()noexcept { return node_descriptor_v<Register<kPhaseInit>>; }
}

///	@brief	Initは引数に受け取るServiceが先、TerminateはInitの逆順。破棄は全てのTerminateの後。
TEST(WorldService, CallsPhasesInDependencyOrder)
{
	g_calls.clear();
	{
		nox::World world;
		world.Init<TestModule>();

		ASSERT_NE(world.GetService<AUser>(), nullptr);
		EXPECT_EQ(world.GetService<AUser>()->base_value, 1);
		EXPECT_EQ(world.GetService<Missing>(), nullptr);
	}

	const std::vector<std::string_view> expected{ "ZBase::Init", "AUser::Init", "AUser::Terminate", "ZBase::Terminate", "~ZBase", "~AUser" };
	EXPECT_EQ(g_calls, expected);
}

///	@brief	Updateは1回の呼び出しで1度ずつ、同じ型の中はメソッド名の順に呼ぶ。登録していないServiceのポインタはnullptrになる。
TEST(WorldService, UpdatePassesArgumentsByType)
{
	nox::World world;
	world.Init<TestModule>();
	world.Update();
	world.Update();

	const AUser& user = *world.GetService<AUser>();
	EXPECT_EQ(user.update_count, 2);
	EXPECT_EQ(user.world, &world);
	EXPECT_TRUE(user.is_missing_null);
	EXPECT_EQ(user.base_value, 2);
	EXPECT_EQ(world.GetService<ZBase>()->value, 3);
}

///	@brief	毎フレームの実行はヒープを確保しない。
TEST(WorldService, UpdateDoesNotAllocate)
{
	nox::World world;
	world.Init<TestModule>();

	const nox::uint64 before = nox::memory::GetAllocationCounters().allocate_count;
	for (nox::int32 i = 0; i < 100; ++i)
	{
		world.Update();
	}
	EXPECT_EQ(nox::memory::GetAllocationCounters().allocate_count, before);
}

///	@brief	Initの引数が循環していたら、順番を決めずに失敗を返す。
TEST(WorldService, BuildFailsOnCyclicInit)
{
	nox::World world;
	nox::ServiceContainer services;
	services.Register<CycleA>();
	services.Register<CycleB>();

	const std::array<const nox::NodeDescriptor*, 2> descriptors{ &CycleA::GetNodeDescriptor(), &CycleB::GetNodeDescriptor() };
	nox::UpdaterGraph graph;
	graph.Add(descriptors);
	EXPECT_FALSE(graph.Build(world, services));
}
