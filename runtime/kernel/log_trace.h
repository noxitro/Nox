// Copyright (c) 2023-2026 noxitro
// SPDX-License-Identifier: MIT

///	@file	log_trace.h
///	@brief	ログ出力
#pragma once

#include	<array>
#include	<cstddef>
#include	<functional>
#include	<source_location>
#include	<string_view>
#include	<utility>
#include	"advanced_type.h"
#include	"convert_string.h"
#include	"string_format.h"

/// @brief		ログID構造体の定義名前空間
namespace nox::log_id
{
	/// @brief		ログID
	/// @details	ログの分類に使うASCII文字列。inline constexpr の定数として定義し、NOX_INFO_LINE などに渡す
	struct LogId final
	{
		/// @brief		最大の長さ
		/// @details	出力時の変換バッファは、これに終端文字を足した大きさで確保する
		static constexpr std::size_t kMaxLength = 127;

		std::u8string_view value;

		consteval explicit LogId(std::u8string_view v) : value(v)
		{
			//	定数評価中のthrowはコンパイルエラーになる
			if (v.size() > kMaxLength)
			{
				throw "LogId is too long";
			}

			for (const char8_t c : v)
			{
				if (c > 0x7F)
				{
					throw "LogId must be ASCII";
				}
			}
		}
	};

	/// @brief 無効なログID
	inline constexpr LogId kInvalid{ u8"Invalid" };
}

namespace nox::debug
{
	/// @brief ログタイプ
	enum class LogLevel : uint8
	{
		Info,
		Warning,
		Error,
		_Max
	};

	struct LogHandlerArgs
	{
		nox::uint32 column;
		nox::debug::LogLevel level;
		std::u8string_view message;
		std::u8string_view callstack;
		std::u8string_view channel;
	};

	void AttachLogHandler(std::function<void(const nox::debug::LogHandlerArgs&)>);
	void DetachLogHandler();

	namespace detail
	{
		void	TraceDirect(LogLevel log_category, const std::u8string_view category, const std::u8string_view message, bool isNewLine, const std::source_location& source_location);
		void	TraceDirect(LogLevel log_category, const std::u8string_view category, const std::u16string_view message, bool isNewLine, const std::source_location& source_location);

		//template<class... Args>
		//void	TraceDirectArgs(LogCategory log_category, const std::u16string_view category, bool isNewLine, const std::source_location& source_location, const std::u32string_view message, Args&&...args)
		//{
		//	//	動的メモリ確保を行わないように確保済みのバッファを使用
		//	std::array<nox::char32, 5096> buffer = { 0 };
		//	nox::util::Format(buffer, message.data(), std::forward<Args>(args)...);

		//	nox::debug::detail::TraceDirect(log_category, category, buffer.data(), isNewLine, source_location);
		//}

		template<class... Args>
		void	TraceDirectArgs(LogLevel log_category, const std::u8string_view category, bool isNewLine, const std::source_location& source_location, const std::u8string_view message, Args&&...args)
		{
			//	動的メモリ確保を行わないように確保済みのバッファを使用
			std::array<nox::char8, 5096> buffer = { 0 };
			nox::util::Format(buffer, message.data(), std::forward<Args>(args)...);

			nox::debug::detail::TraceDirect(log_category, category, buffer.data(), isNewLine, source_location);
		}

		template<class... Args>
		void	TraceDirectArgs(LogLevel log_category, const std::u8string_view category, bool isNewLine, const std::source_location& source_location, const std::u16string_view message, Args&&...args)
		{
			//	動的メモリ確保を行わないように確保済みのバッファを使用
			std::array<nox::char16, 5096> buffer = { 0 };
			nox::util::Format(buffer, message.data(), std::forward<Args>(args)...);

			nox::debug::detail::TraceDirect(log_category, category, buffer.data(), isNewLine, source_location);
		}

	}

	template<class... Args>
	inline	void	LogTraceArgs(LogLevel log_category, const nox::log_id::LogId& log_id, const std::source_location& source_location, const std::u8string_view message, Args&&... args)
	{
		nox::debug::detail::TraceDirectArgs(log_category, log_id.value, true, source_location, message, std::forward<Args>(args)...);
	}

	template<class... Args>
	inline	void	LogTraceArgs(LogLevel log_category, const nox::log_id::LogId& log_id, const std::source_location& source_location, const std::u16string_view message, Args&&... args)
	{
		nox::debug::detail::TraceDirectArgs(log_category, log_id.value, true, source_location, message, std::forward<Args>(args)...);
	}
}

#if !NOX_MASTER
/// @brief		ログ出力 レベル：Info
/// @details	フォーマット処理を動的メモリ確保を行わないように確保済みのバッファを使用する
#define NOX_INFO_LINE(LogId, ...) ::nox::debug::LogTraceArgs(::nox::debug::LogLevel::Info, LogId, ::std::source_location::current(), __VA_ARGS__)
#define NOX_WARNING_LINE(LogId, ...) ::nox::debug::LogTraceArgs(::nox::debug::LogLevel::Warning, LogId, ::std::source_location::current(), __VA_ARGS__)
#define NOX_ERROR_LINE(LogId, ...) ::nox::debug::LogTraceArgs(::nox::debug::LogLevel::Error, LogId, ::std::source_location::current(), __VA_ARGS__)
#else
namespace nox::debug
{
	/// @brief		ログ出力の無効化時に引数だけを型検査するためのプローブ
	/// @details	NOX_*_LINE は Master ビルドではログを出さないが、引数を単純に
	///				捨てると 2 つの問題が出る。
	///				  1. ログにしか使っていないローカル変数・引数が未参照になり、
	///				     C4189 / C4100 が湧く。呼び出し側へ [[maybe_unused]] を
	///				     撒く羽目になり、ログ行を書くたびに増え続ける。
	///				  2. Master では引数に何を書いても通ってしまうため、
	///				     開発ビルド側 LogTraceArgs との不整合 (引数の個数・型・LogId の
	///				     取り違え) を Master ビルドで検出できない。
	///				     実際、無効化側が (LodId, message) の 2 引数固定のまま
	///				     壊れていたことに長く気付けなかった。
	///
	///				そこで NOX_*_LINE を sizeof の未評価オペランドへ展開し、
	///				この関数テンプレートの多重定義解決だけを行わせる。
	///				  - 未評価オペランドなので引数は「評価されない」。
	///				    副作用のある式が実行されることはなく、コードも生成されない。
	///				  - odr-use されないため定義は不要。宣言だけを置いてあるので、
	///				    コード生成ゼロは最適化任せではなく言語仕様で保証される。
	///				  - 変数は「参照された」と扱われるので C4189 / C4100 は出ない。
	///
	///				シグネチャは LogTraceArgs の鏡写しにしてある
	///				(log_id + message + Args&&...)。こうしておくと
	///				「開発ビルドで通る呼び出しは Master でも通り、逆も成立する」が
	///				保たれ、引数個数の不一致が構造的に再発しなくなる。
	///				例外は、呼び出しの中で作った不正な LogId。未評価オペランドでは
	///				consteval の検査が働かないので、開発ビルドだけで止まる。
	///
	///				sizeof は完全型を要求するので戻り値は void ではなく int。
	template<class... Args>
	int		LogTraceProbe(const nox::log_id::LogId& log_id, const std::u8string_view message, Args&&... args);

	template<class... Args>
	int		LogTraceProbe(const nox::log_id::LogId& log_id, const std::u16string_view message, Args&&... args);
}

#define NOX_INFO_LINE(LogId, ...) ((void)sizeof(::nox::debug::LogTraceProbe(LogId, __VA_ARGS__)))
#define NOX_WARNING_LINE(LogId, ...) ((void)sizeof(::nox::debug::LogTraceProbe(LogId, __VA_ARGS__)))
#define NOX_ERROR_LINE(LogId, ...) ((void)sizeof(::nox::debug::LogTraceProbe(LogId, __VA_ARGS__)))

#endif // !NOX_MASTER
