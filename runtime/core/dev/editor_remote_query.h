//	Copyright (c) 2023-2026 noxitro
//	SPDX-License-Identifier: MIT

///	@file	editor_remote_query.h
///	@brief	editor_remote_query
#pragma once
#if NOX_DEVELOP
#include	"editor_remote_entity.h"
#include	"editor_remote_response.h"
#include	"../service.h"
#include	"../service_container.h"

namespace nox::dev::editor_remote
{
	/// @brief 受信専用Queryタグ
	/// @details SendQuery不可
	struct IRecvOnlyQueryTag {};

	class QueryBase : public nox::dev::editor_remote::EditorRemoteEntity
	{
		NOX_DECLARE_OBJECT(nox::dev::editor_remote::QueryBase, nox::dev::editor_remote::EditorRemoteEntity);
	public:
		/// @brief Execute()へ渡す応答用バッファのサイズ。これを超える応答はコンパイルエラーになる
		static constexpr std::size_t kResponseStorageSize = 4096;

		inline constexpr QueryBase()noexcept {}
		inline constexpr ~QueryBase() override {}

		/// @brief 受信したQueryを実行する
		/// @param services OnExecute()へ渡すServiceの取得元
		/// @param response_storage 応答を配置するバッファ。kResponseStorageSize以上で、nox::Objectのアラインメントに揃えること
		/// @return 応答。返すものが無ければnullptr
		virtual nox::PlacementObject<nox::dev::editor_remote::Response> Execute(const nox::ServiceContainer& services, std::span<nox::uint8> response_storage)const = 0;
	};

	namespace detail
	{
		/// @brief 参照・ポインタ・constを外した、引数の中身の型
		template<class Arg>
		using query_argument_value_t = std::remove_const_t<std::remove_pointer_t<std::remove_reference_t<Arg>>>;

		/// @brief 応答を受け取る引数か (Response派生の非const参照)
		template<class Arg>
		inline constexpr bool is_query_response_argument_v =
			std::is_lvalue_reference_v<Arg> &&
			std::is_const_v<std::remove_reference_t<Arg>> == false &&
			std::derived_from<nox::dev::editor_remote::detail::query_argument_value_t<Arg>, nox::dev::editor_remote::Response>;

		/// @brief Serviceを受け取る引数か (参照なら必須、ポインタなら無いときにnullptrを渡す)
		template<class Arg>
		inline constexpr bool is_query_service_argument_v =
			(std::is_lvalue_reference_v<Arg> || std::is_pointer_v<Arg>) &&
			std::derived_from<nox::dev::editor_remote::detail::query_argument_value_t<Arg>, nox::detail::ServiceBase>;

		/// @brief 引数の並びから応答の型を選ぶ。応答を受け取らないならResponse
		template<class... Args>
		struct query_response : std::type_identity<nox::dev::editor_remote::Response> {};

		template<class Arg, class... Rest>
		struct query_response<Arg, Rest...> : std::conditional_t<
			nox::dev::editor_remote::detail::is_query_response_argument_v<Arg>,
			std::type_identity<nox::dev::editor_remote::detail::query_argument_value_t<Arg>>,
			nox::dev::editor_remote::detail::query_response<Rest...>> {};

		/// @brief Serviceを受け取る引数なら、渡すServiceを引く
		/// @return 参照で受け取るServiceが見つからないときだけfalse
		template<class Arg>
		inline bool ResolveQueryArgument(
			[[maybe_unused]] const nox::ServiceContainer& services,
			[[maybe_unused]] nox::dev::editor_remote::detail::query_argument_value_t<Arg>*& value)
		{
			if constexpr (nox::dev::editor_remote::detail::is_query_service_argument_v<Arg>)
			{
				value = services.Get<nox::dev::editor_remote::detail::query_argument_value_t<Arg>>();
				return std::is_pointer_v<Arg> || value != nullptr;
			}
			else
			{
				return true;
			}
		}

		/// @brief 引いておいた実体を、引数の型 (参照かポインタ) に直す
		template<class Arg, class ResponseType>
		inline constexpr Arg ToQueryArgument(
			[[maybe_unused]] nox::dev::editor_remote::detail::query_argument_value_t<Arg>* const value,
			[[maybe_unused]] ResponseType* const response)noexcept
		{
			if constexpr (nox::dev::editor_remote::detail::is_query_response_argument_v<Arg>)
			{
				return *response;
			}
			else if constexpr (std::is_pointer_v<Arg>)
			{
				return value;
			}
			else
			{
				return *value;
			}
		}
	}

	/// @brief		Queryの基底。継承先でOnExecuteを実装すると、受信したときに呼ばれる
	/// @details	OnExecuteは public の const メンバ関数で、使うものを引数に好きな順で並べる。引数の型はコンパイル時に解析するので、登録は要らない。
	///				- Serviceの参照	: 見つからなければアサートし、OnExecuteを呼ばない
	///				- Serviceのポインタ	: 見つからなければnullptrを渡す
	///				- Response派生の参照	: 応答。渡されたバッファに配置してから渡し、呼び出しの後で送信する (1つまで)
	/// @tparam T 継承先の型
	template<class T>
	class Query : public nox::dev::editor_remote::QueryBase
	{
		NOX_DECLARE_OBJECT(Query<T>, nox::dev::editor_remote::QueryBase);
	public:
		nox::PlacementObject<nox::dev::editor_remote::Response> Execute(const nox::ServiceContainer& services, std::span<nox::uint8> response_storage)const override final;

	private:
		template<class... Args>
		nox::PlacementObject<nox::dev::editor_remote::Response> Invoke(const nox::ServiceContainer& services, std::span<nox::uint8> response_storage, std::type_identity<std::tuple<Args...>>)const;
	};

	//	クラスの外で定義して暗黙のinlineを避ける。生成コードは extern template で宣言し、
	//	引数のServiceが完全型になる .g.cpp だけで実体化する (.g.h は前方宣言だけで済む)。
	template<class T>
	nox::PlacementObject<nox::dev::editor_remote::Response> Query<T>::Execute(
		[[maybe_unused]] const nox::ServiceContainer& services,
		[[maybe_unused]] std::span<nox::uint8> response_storage)const
	{
		if constexpr (requires { &T::OnExecute; })
		{
			static_assert(std::is_void_v<nox::function_result_t<decltype(&T::OnExecute)>>, "OnExecuteの戻り値はvoidです。応答は引数 (Response派生の参照) で受け取ってください");
			return this->Invoke(services, response_storage, std::type_identity<nox::function_args_tuple_t<decltype(&T::OnExecute)>>{});
		}
		else
		{
			//	送信専用のQuery
			return nullptr;
		}
	}

	template<class T>
	template<class... Args>
	nox::PlacementObject<nox::dev::editor_remote::Response> Query<T>::Invoke(
		[[maybe_unused]] const nox::ServiceContainer& services,
		[[maybe_unused]] std::span<nox::uint8> response_storage,
		std::type_identity<std::tuple<Args...>>)const
	{
		static_assert(((nox::dev::editor_remote::detail::is_query_response_argument_v<Args> || nox::dev::editor_remote::detail::is_query_service_argument_v<Args>) && ...),
			"OnExecuteの引数に書けるのは、Serviceの参照かポインタ、Response派生の参照だけです");
		static_assert((static_cast<std::size_t>(nox::dev::editor_remote::detail::is_query_response_argument_v<Args>) + ... + 0u) <= 1u,
			"OnExecuteで受け取れる応答は1つだけです");

		using ResponseType = typename nox::dev::editor_remote::detail::query_response<Args...>::type;
		static_assert(sizeof(ResponseType) <= kResponseStorageSize, "応答がバッファに収まりません");

		//	引数ごとの実体のポインタ
		std::tuple<nox::dev::editor_remote::detail::query_argument_value_t<Args>*...> values{};
		const bool is_ready = std::apply([&services](auto*&... value)
			{
				return (nox::dev::editor_remote::detail::ResolveQueryArgument<Args>(services, value) && ...);
			}, values);
		if (is_ready == false)
		{
			NOX_ASSERT(false, u8"OnExecuteが受け取るServiceが登録されていません:{0}", nox::reflection::Typeof<T>().GetTypeName());
			return nullptr;
		}

		//	応答は、Serviceが揃ってから配置する
		nox::PlacementObject<ResponseType> response = [&response_storage]() -> nox::PlacementObject<ResponseType>
			{
				if constexpr ((nox::dev::editor_remote::detail::is_query_response_argument_v<Args> || ...))
				{
					return nox::PlacementObject<ResponseType>::Construct(response_storage);
				}
				else
				{
					return nullptr;
				}
			}();

		std::apply([this, &response](auto*... value)
			{
				static_cast<const T&>(*this).OnExecute(nox::dev::editor_remote::detail::ToQueryArgument<Args>(value, response.operator->())...);
			}, values);

		return response;
	}
}
#endif // NOX_DEVELOP