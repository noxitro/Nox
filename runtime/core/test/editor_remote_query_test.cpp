//	Copyright (c) 2023-2026 noxitro
//	SPDX-License-Identifier: MIT

///	@file	editor_remote_query_test.cpp
///	@brief	nox::dev::editor_remote::Query<T> が OnExecute() の引数を型から解決することの検証。
///	@details	通信はせず、受信側が呼ぶ Execute() を直接呼ぶ。
#include	"pch.h"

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

	/// @brief 参照・ポインタ・応答を混ぜて受け取る
	class MixedQuery final : public nox::dev::editor_remote::Query<MixedQuery>
	{
		NOX_DECLARE_OBJECT(MixedQuery, nox::dev::editor_remote::Query<MixedQuery>);
	public:
		void OnExecute(UnregisteredService* unregistered_service, TestResponse& response, const TestService& service)const
		{
			response.value = service.value;
			response.is_unregistered_service_null = unregistered_service == nullptr;
		}
	};

	/// @brief Serviceだけを受け取り、応答を返さない
	class NoResponseQuery final : public nox::dev::editor_remote::Query<NoResponseQuery>
	{
		NOX_DECLARE_OBJECT(NoResponseQuery, nox::dev::editor_remote::Query<NoResponseQuery>);
	public:
		void OnExecute(TestService& service)const
		{
			++service.value;
		}
	};

	/// @brief OnExecuteを持たない (送信専用)
	class SendOnlyQuery final : public nox::dev::editor_remote::Query<SendOnlyQuery>
	{
		NOX_DECLARE_OBJECT(SendOnlyQuery, nox::dev::editor_remote::Query<SendOnlyQuery>);
	};

	class EditorRemoteQueryTest : public ::testing::Test
	{
	protected:
		EditorRemoteQueryTest()
		{
			services_.Register<TestService>();
		}

		~EditorRemoteQueryTest()override
		{
			//	ServiceContainerは登録したServiceを破棄しない
			delete services_.Get<TestService>();
		}

		nox::ServiceContainer services_;
		alignas(alignof(nox::Object)) std::array<nox::uint8, nox::dev::editor_remote::QueryBase::kResponseStorageSize> storage_{};
	};
}

///	@brief	引数の順番によらず、型に合ったものが渡り、応答は渡したバッファの中に作られる。
TEST_F(EditorRemoteQueryTest, ResolvesArgumentsByType)
{
	services_.Get<TestService>()->value = 42;

	const MixedQuery query;
	const nox::PlacementObject<nox::dev::editor_remote::Response> result = query.Execute(services_, storage_);

	const nox::dev::editor_remote::Response* const response = result;
	ASSERT_NE(response, nullptr);
	EXPECT_EQ(static_cast<const void*>(response), static_cast<const void*>(storage_.data()));
	EXPECT_EQ(static_cast<const TestResponse*>(response)->value, 42);
	EXPECT_TRUE(static_cast<const TestResponse*>(response)->is_unregistered_service_null);
}

///	@brief	応答を受け取らないQueryは、実行だけして何も返さない。
TEST_F(EditorRemoteQueryTest, ReturnsNullWithoutResponseArgument)
{
	const NoResponseQuery query;
	const nox::PlacementObject<nox::dev::editor_remote::Response> result = query.Execute(services_, storage_);

	EXPECT_EQ(static_cast<const nox::dev::editor_remote::Response*>(result), nullptr);
	EXPECT_EQ(services_.Get<TestService>()->value, 1);
}

///	@brief	OnExecuteを書かなければ、何もしない。
TEST_F(EditorRemoteQueryTest, DoesNothingWithoutOnExecute)
{
	const SendOnlyQuery query;
	const nox::PlacementObject<nox::dev::editor_remote::Response> result = query.Execute(services_, storage_);

	EXPECT_EQ(static_cast<const nox::dev::editor_remote::Response*>(result), nullptr);
}

#endif // NOX_DEVELOP
