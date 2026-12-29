//	Copyright (c) 2023-2026 noxitro
//	SPDX-License-Identifier: MIT

///	@file	editor_remote_query.h
///	@brief	editor_remote_query
#pragma once
#if NOX_DEVELOP
#include	"editor_remote_entity.h"

namespace nox::legacy
{
	class World;
}

namespace nox::dev::editor_remote
{
	/// @brief 受信専用Queryタグ
	/// @details SendQuery不可
	struct IRecvOnlyQueryTag {};

	class Response;
	class QueryBase : public nox::dev::editor_remote::EditorRemoteEntity
	{
		NOX_DECLARE_OBJECT(nox::dev::editor_remote::QueryBase, nox::dev::editor_remote::EditorRemoteEntity);
	public:
		inline constexpr QueryBase()noexcept {}
		inline constexpr ~QueryBase() override {}	

		virtual void Execute()const = 0;
	};

	/// @brief 継承先でOnExecuteを実装すると呼ばれる
	/// @tparam T 
	template<class T>
	class Query : public nox::dev::editor_remote::QueryBase
	{
		NOX_DECLARE_OBJECT(nox::dev::editor_remote::Query, nox::dev::editor_remote::QueryBase);
	public:

		inline void Execute()const override final
		{
			//	T::OnExecute()の引数を解析して実行する
		}
	};

}
#endif // NOX_DEVELOP