//	Copyright (c) 2023-2026 noxitro
//	SPDX-License-Identifier: MIT

///	@file	editor_remote_query_base.h
///	@brief	editor_remote_query_base
#pragma once
#if NOX_DEVELOP
#include	"editor_remote_entity.h"

namespace nox
{
	class World;
}

namespace nox::dev::editor_remote
{
	class Response;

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
}
#endif // NOX_DEVELOP
