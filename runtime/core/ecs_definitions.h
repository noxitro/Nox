//	Copyright (c) 2023-2026 noxitro
//	SPDX-License-Identifier: MIT

///	@file	ecs_definitions.h
///	@brief	ecs_definitions
#pragma once

/// @brief	ECS関係の型宣言に問題がないかコンパイル時チェックを行うマクロ（定義しなくても良い）
///			型定義の中で書くこと。
///			EntitySystemのOnUpdate / OnAdd / OnRemoveをprivateに書くときは必要 (登録用の入口をfriendにするため)
/// @tparam Class チェック対象のクラス
#define NOX_ECS_DECLARE_VERIFY(Class)\
	private:\
		friend struct ::nox::detail::EcsAccess;\
		inline consteval void EcsVerify()const noexcept \
		{\
			static_assert(std::is_same_v<Class, std::remove_cvref_t<decltype(*this)>>, "Class type mismatch"); \
			static_assert(Class::StaticDeclareVerify());\
		}\
	public:

namespace nox::detail
{
	/// @brief ECSの型のprivateなメソッドとオプションを、登録のときに読むための入口
	struct EcsAccess;
}