//	Copyright (c) 2023-2026 noxitro
//	SPDX-License-Identifier: MIT

///	@file	editor_remote_query.h
///	@brief	editor_remote_query
#pragma once
#if NOX_DEVELOP
#include	"editor_remote_entity.h"
#include	"editor_remote_response.h"
#include	"../service.h"
#include	"../world.h"

namespace nox::dev::editor_remote
{
	/// @brief 受信専用Queryタグ
	/// @details SendQuery不可
	struct IRecvOnlyQueryTag {};

	class QueryBase : public nox::dev::editor_remote::EditorRemoteEntity
	{
		NOX_DECLARE_OBJECT(nox::dev::editor_remote::QueryBase, nox::dev::editor_remote::EditorRemoteEntity);
	public:
		/// @brief 受信したQueryを配置するバッファのサイズ。これを超えるQueryはコンパイルエラーになる
		static constexpr std::size_t kQueryStorageSize = 4096;
		/// @brief Execute()へ渡す応答用バッファのサイズ。これを超える応答はコンパイルエラーになる
		static constexpr std::size_t kResponseStorageSize = 4096;

		inline constexpr QueryBase()noexcept {}
		inline constexpr ~QueryBase() override {}

		/// @brief 受信したQueryを実行する
		/// @param world ハンドラへ渡すServiceの取得元
		/// @param response_storage 応答を配置するバッファ。kResponseStorageSize以上で、nox::Objectのアラインメントに揃えること
		/// @return 応答。返すものが無ければnullptr
		virtual nox::PlacementObject<nox::dev::editor_remote::Response> Execute(const nox::World& world, std::span<nox::uint8> response_storage)const = 0;
	};

	namespace detail
	{
		/// @brief 応答を受け取る引数か (Response派生の非const参照)
		template<class Arg>
		inline constexpr bool is_query_response_argument_v =
			std::is_lvalue_reference_v<Arg> &&
			std::is_const_v<std::remove_reference_t<Arg>> == false &&
			std::derived_from<nox::detail::argument_value_t<Arg>, nox::dev::editor_remote::Response>;

		/// @brief 引数の並びから応答の型を選ぶ。応答を受け取らないならResponse
		template<class... Args>
		struct query_response : std::type_identity<nox::dev::editor_remote::Response> {};

		template<class Arg, class... Rest>
		struct query_response<Arg, Rest...> : std::conditional_t<
			nox::dev::editor_remote::detail::is_query_response_argument_v<Arg>,
			std::type_identity<nox::detail::argument_value_t<Arg>>,
			nox::dev::editor_remote::detail::query_response<Rest...>> {};

		/// @brief Serviceを受け取る引数なら、渡すServiceを引く
		/// @return 参照で受け取るServiceが見つからないときだけfalse
		template<class Arg>
		inline bool ResolveQueryArgument(
			[[maybe_unused]] const nox::World& world,
			[[maybe_unused]] nox::detail::argument_value_t<Arg>*& value)
		{
			if constexpr (nox::detail::is_service_argument_v<Arg>)
			{
				value = world.GetService<nox::detail::argument_value_t<Arg>>();
				return std::is_pointer_v<Arg> || value != nullptr;
			}
			else
			{
				return true;
			}
		}

		/// @brief 引いておいた実体を、引数の型 (参照かポインタ) に直す
		template<class T, class Arg, class ResponseType>
		inline constexpr Arg ToQueryArgument(
			[[maybe_unused]] const T& query,
			[[maybe_unused]] const nox::World& world,
			[[maybe_unused]] nox::detail::argument_value_t<Arg>* const value,
			[[maybe_unused]] ResponseType* const response)noexcept
		{
			if constexpr (std::same_as<Arg, const T&>)
			{
				return query;
			}
			else if constexpr (std::same_as<Arg, const nox::World&>)
			{
				return world;
			}
			else if constexpr (nox::dev::editor_remote::detail::is_query_response_argument_v<Arg>)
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

	/// @brief		Queryの基底。受信したときの処理は、継承先の GetExecuteHandler() が返すラムダに書く
	/// @details	ヘッダには static Handler GetExecuteHandler()noexcept; とだけ書き、本体は .cpp に書く。
	///				ラムダの引数には、使うものを好きな順で並べる。引数を変えても、直すのは .cpp だけで済む。
	///				- 自分自身のconst参照	: 受信したQuery
	///				- Serviceの参照	: 見つからなければアサートし、ラムダを呼ばない
	///				- Serviceのポインタ	: 見つからなければnullptrを渡す
	///				- Response派生の参照	: 応答。渡されたバッファに配置してから渡し、呼び出しの後で送信する (1つまで)
	///				- const nox::World&	: World全体。実行順のように、どのServiceも持っていないものを見せるときだけ使う
	///				GetExecuteHandler() を宣言しなければ、送信専用のQueryになる。
	/// @code
	///	auto GetMainSceneView::GetExecuteHandler()noexcept -> Handler
	///	{
	///		return [](nox::SceneManager& scene_manager, SceneViewInfo& response)
	///		{
	///			response.SetMainWindowHandle(...);
	///		};
	///	}
	/// @endcode
	/// @tparam T 継承先の型
	template<class T>
	class Query : public nox::dev::editor_remote::QueryBase
	{
		NOX_DECLARE_OBJECT(Query<T>, nox::dev::editor_remote::QueryBase);
	private:
		template<class U = T>
		static constexpr bool HasOnExecuteHandler = requires{ &U::GetExecuteHandler; };

	public:
		/// @brief 受信したときに呼ぶ関数。捕捉なしのラムダから暗黙に変換する
		struct Handler final
		{
			template<class Lambda>
			inline constexpr Handler(Lambda)noexcept :
				func(Query::MakeFunction<Lambda>(std::type_identity<nox::function_args_tuple_t<decltype(&Lambda::operator())>>{}))
			{
			}

			nox::PlacementObject<nox::dev::editor_remote::Response>(*func)(const nox::dev::editor_remote::QueryBase& query, const nox::World& world, std::span<nox::uint8> response_storage);
		};

		inline nox::PlacementObject<nox::dev::editor_remote::Response> Execute([[maybe_unused]] const nox::World& world, [[maybe_unused]] std::span<nox::uint8> response_storage)const override final
		{
			if constexpr (HasOnExecuteHandler<T>)
			{
				static_assert(sizeof(T) <= kQueryStorageSize, "Queryが受信バッファに収まりません");
				const auto handler = T::GetExecuteHandler();
				return handler.func(*this, world, response_storage);
			}
			else
			{
				//	送信専用のQuery
				return nullptr;
			}
		}

	private:
		template<class Lambda, class... Args>
		static consteval auto MakeFunction(std::type_identity<std::tuple<Args...>>)noexcept
		{
			static_assert(std::is_empty_v<Lambda>, "GetExecuteHandlerで返せるのは、捕捉なしのラムダだけです");
			static_assert(std::is_void_v<nox::function_result_t<decltype(&Lambda::operator())>>, "ラムダの戻り値はvoidです。応答は引数 (Response派生の参照) で受け取ってください");
			static_assert(((std::same_as<Args, const T&> || nox::dev::editor_remote::detail::is_query_response_argument_v<Args> || nox::detail::is_service_argument_v<Args> || std::same_as<Args, const nox::World&>) && ...),
				"ラムダの引数に書けるのは、自分自身のconst参照、Serviceの参照かポインタ、Response派生の参照、const nox::World& だけです");
			static_assert((static_cast<std::size_t>(nox::dev::editor_remote::detail::is_query_response_argument_v<Args>) + ... + 0u) <= 1u,
				"ラムダで受け取れる応答は1つだけです");
			return &Query::Invoke<Lambda, Args...>;
		}

		template<class Lambda, class... Args>
		static nox::PlacementObject<nox::dev::editor_remote::Response> Invoke(
			[[maybe_unused]] const nox::dev::editor_remote::QueryBase& query,
			[[maybe_unused]] const nox::World& world,
			[[maybe_unused]] std::span<nox::uint8> response_storage)
		{
			using ResponseType = typename nox::dev::editor_remote::detail::query_response<Args...>::type;
			static_assert(sizeof(ResponseType) <= kResponseStorageSize, "応答がバッファに収まりません");

			//	引数ごとの実体のポインタ
			std::tuple<nox::detail::argument_value_t<Args>*...> values{};
			const bool is_ready = std::apply([&world](auto*&... value)
				{
					return (nox::dev::editor_remote::detail::ResolveQueryArgument<Args>(world, value) && ...);
				}, values);
			if (is_ready == false)
			{
				NOX_ASSERT(false, u8"Queryが受け取るServiceが登録されていません:{0}", nox::reflection::Typeof<T>().GetTypeName());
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

			std::apply([&query, &world, &response](auto*... value)
				{
					Lambda{}(nox::dev::editor_remote::detail::ToQueryArgument<T, Args>(static_cast<const T&>(query), world, value, response.operator->())...);
				}, values);

			return response;
		}
	};
}
#endif // NOX_DEVELOP