//	Copyright (c) 2023-2026 noxitro
//	SPDX-License-Identifier: MIT

///	@file	editor_remote_query_test.cpp
///	@brief	nox::dev::editor_remote::Query<T> が GetExecuteHandler() の返すラムダの引数を型から解決することの検証。
///	@details	通信はせず、受信側が呼ぶ Execute() を直接呼ぶ。
#include	"pch.h"
#include	"world_test_module.h"

#if NOX_DEVELOP

namespace
{
	class TestService final : public nox::Service<TestService>
	{
		NOX_ECS_DECLARE_VERIFY(TestService);
	public:
		static const nox::NodeDescriptor& GetNodeDescriptor()noexcept
		{
			return node_descriptor_v<>;
		}

		nox::int32 value = 0;
	};

	class UnregisteredService final : public nox::Service<UnregisteredService>
	{
		NOX_ECS_DECLARE_VERIFY(UnregisteredService);
	public:
		static const nox::NodeDescriptor& GetNodeDescriptor()noexcept
		{
			return node_descriptor_v<>;
		}
	};

	class TestResponse final : public nox::dev::editor_remote::Response
	{
		NOX_DECLARE_OBJECT(TestResponse, nox::dev::editor_remote::Response);
	public:
		nox::int32 value = 0;
		bool is_unregistered_service_null = false;
	};

	/// @brief 自分自身・参照・ポインタ・応答を混ぜて受け取る
	class MixedQuery final : public nox::dev::editor_remote::Query<MixedQuery>
	{
		NOX_DECLARE_OBJECT(MixedQuery, nox::dev::editor_remote::Query<MixedQuery>);
	public:
		static Handler GetExecuteHandler()noexcept;

		nox::int32 offset = 0;
	};

	auto MixedQuery::GetExecuteHandler()noexcept -> Handler
	{
		return [](UnregisteredService* unregistered_service, TestResponse& response, const MixedQuery& query, const TestService& service)
		{
			response.value = service.value + query.offset;
			response.is_unregistered_service_null = unregistered_service == nullptr;
		};
	}

	/// @brief Serviceだけを受け取り、応答を返さない
	class NoResponseQuery final : public nox::dev::editor_remote::Query<NoResponseQuery>
	{
		NOX_DECLARE_OBJECT(NoResponseQuery, nox::dev::editor_remote::Query<NoResponseQuery>);
	public:
		static Handler GetExecuteHandler()noexcept;
	};

	auto NoResponseQuery::GetExecuteHandler()noexcept -> Handler
	{
		return [](TestService& service)
		{
			++service.value;
		};
	}

	/// @brief GetExecuteHandlerを持たない (送信専用)
	class SendOnlyQuery final : public nox::dev::editor_remote::Query<SendOnlyQuery>
	{
		NOX_DECLARE_OBJECT(SendOnlyQuery, nox::dev::editor_remote::Query<SendOnlyQuery>);
	};

	/// @brief Worldを受け取る
	class WorldQuery final : public nox::dev::editor_remote::Query<WorldQuery>
	{
		NOX_DECLARE_OBJECT(WorldQuery, nox::dev::editor_remote::Query<WorldQuery>);
	public:
		static Handler GetExecuteHandler()noexcept;
	};

	auto WorldQuery::GetExecuteHandler()noexcept -> Handler
	{
		return [](TestResponse& response, const nox::World& world)
		{
			response.value = world.GetService<TestService>()->value;
		};
	}

	struct Item final : public nox::Component<Item>
	{
		nox::int32 value;
	};

	/// @brief 番号の数だけ並べるための型
	template<std::size_t index>
	struct ManySystem final : public nox::EntitySystem<ManySystem<index>>
	{
		static void OnUpdate(const Item&) {}
	};

	struct AfterSystem final : public nox::EntitySystem<AfterSystem, nox::RunAfter<ManySystem<0>>>
	{
		static void OnUpdate(const Item&) {}
	};

	/// @brief 依存グラフの応答の文字列を、行に分ける
	std::vector<std::string> RequestGraphLines(const nox::World& world, const std::span<nox::uint8> storage)
	{
		const nox::dev::editor_remote::GetRuntimeDependencyGraphQuery query;
		const nox::PlacementObject<nox::dev::editor_remote::Response> result = query.Execute(world, storage);
		const nox::dev::editor_remote::Response* const response = result;
		const std::u8string_view text = static_cast<const nox::dev::editor_remote::RuntimeDependencyGraphResponse*>(response)->GetGraphText();

		//	途中で切れた行があれば、最後の要素に残る
		std::vector<std::string> lines;
		for (const auto line : text | std::views::split(u8'\n'))
		{
			lines.emplace_back(line.begin(), line.end());
		}
		return lines;
	}

	class TestModule final : public nox::EngineModule
	{
		NOX_DECLARE_OBJECT(TestModule, nox::EngineModule);
	public:
		void Register(nox::WorldRegistery& registery)const override
		{
			registery.Register<TestService>();
		}
	};

	class EditorRemoteQueryTest : public ::testing::Test
	{
	protected:
		EditorRemoteQueryTest()
		{
			world_.Init<TestModule>();
		}

		nox::World world_;
		alignas(alignof(nox::Object)) std::array<nox::uint8, nox::dev::editor_remote::QueryBase::kResponseStorageSize> storage_{};
	};
}

///	@brief	引数の順番によらず、型に合ったものが渡り、応答は渡したバッファの中に作られる。
TEST_F(EditorRemoteQueryTest, ResolvesArgumentsByType)
{
	world_.GetService<TestService>()->value = 42;

	MixedQuery query;
	query.offset = 100;
	const nox::PlacementObject<nox::dev::editor_remote::Response> result = query.Execute(world_, storage_);

	const nox::dev::editor_remote::Response* const response = result;
	ASSERT_NE(response, nullptr);
	EXPECT_EQ(static_cast<const void*>(response), static_cast<const void*>(storage_.data()));
	EXPECT_EQ(static_cast<const TestResponse*>(response)->value, 142);
	EXPECT_TRUE(static_cast<const TestResponse*>(response)->is_unregistered_service_null);
}

///	@brief	Worldを受け取ると、Execute() に渡したWorldがそのまま渡る。
TEST_F(EditorRemoteQueryTest, PassesWorld)
{
	world_.GetService<TestService>()->value = 7;

	const WorldQuery query;
	const nox::PlacementObject<nox::dev::editor_remote::Response> result = query.Execute(world_, storage_);

	const nox::dev::editor_remote::Response* const response = result;
	ASSERT_NE(response, nullptr);
	EXPECT_EQ(static_cast<const TestResponse*>(response)->value, 7);
}

///	@brief	実行順のグラフを、Editorが読む形 (NODEとEDGEの行) で返す。
TEST_F(EditorRemoteQueryTest, RespondsOrderGraph)
{
	nox::World world;
	world.Init<nox::test::ModuleOf<AfterSystem, ManySystem<0>>>();

	const auto to_node_line = [](const std::string_view prefix, const nox::reflection::Type& type, const std::string_view suffix)
		{
			std::string line(prefix);
			line += type.GetTypeName();
			line += suffix;
			return line;
		};
	const std::vector<std::string> expected{
		to_node_line("NODE|n0|", nox::reflection::Typeof<ManySystem<0>>(), "|OnUpdate|Update|0"),
		to_node_line("NODE|n1|", nox::reflection::Typeof<AfterSystem>(), "|OnUpdate|Update|1"),
		"EDGE|n0|n1|depends",
		"" };
	EXPECT_EQ(RequestGraphLines(world, storage_), expected);
}

///	@brief	応答に入りきらないときは、行の途中で切らずに、残りの行を捨てる。
TEST_F(EditorRemoteQueryTest, TruncatesOrderGraphAtLineEnd)
{
	static constexpr std::size_t kSystemCount = 100u;
	nox::World world;
	[&world]<std::size_t... Indices>(std::index_sequence<Indices...>)
		{
			world.Init<nox::test::ModuleOf<ManySystem<Indices>...>>();
		}(std::make_index_sequence<kSystemCount>{});

	std::vector<std::string> lines = RequestGraphLines(world, storage_);
	ASSERT_FALSE(lines.empty());
	EXPECT_TRUE(lines.back().empty());
	lines.pop_back();

	EXPECT_GT(lines.size(), 10u);
	EXPECT_LT(lines.size(), kSystemCount);
	for (const std::string& line : lines)
	{
		EXPECT_TRUE(line.starts_with("NODE|n"));
		EXPECT_EQ(std::ranges::count(line, '|'), 5);
	}
}

///	@brief	応答を受け取らないQueryは、実行だけして何も返さない。
TEST_F(EditorRemoteQueryTest, ReturnsNullWithoutResponseArgument)
{
	const NoResponseQuery query;
	const nox::PlacementObject<nox::dev::editor_remote::Response> result = query.Execute(world_, storage_);

	EXPECT_EQ(static_cast<const nox::dev::editor_remote::Response*>(result), nullptr);
	EXPECT_EQ(world_.GetService<TestService>()->value, 1);
}

///	@brief	GetExecuteHandlerを書かなければ、何もしない。
TEST_F(EditorRemoteQueryTest, DoesNothingWithoutExecuteHandler)
{
	const SendOnlyQuery query;
	const nox::PlacementObject<nox::dev::editor_remote::Response> result = query.Execute(world_, storage_);

	EXPECT_EQ(static_cast<const nox::dev::editor_remote::Response*>(result), nullptr);
}

#endif // NOX_DEVELOP
