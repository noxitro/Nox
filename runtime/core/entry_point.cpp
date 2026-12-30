//	Copyright (c) 2023-2026 noxitro
//	SPDX-License-Identifier: MIT

///	@file	entry_point.cpp
///	@brief	entry_point
#include	"pch.h"
#include	"entry_point.h"

//#include	"application.h"
#include	"world.h"
#include	"log_id.h"
#include	"log_service.h"

namespace
{
	/// @brief 1 tick の長さ
	constexpr std::chrono::nanoseconds kTickDuration{ std::chrono::nanoseconds(std::chrono::seconds(1)) / 60 };
	/// @brief 遅れたときに、続けて取り戻すtickの上限。超えた分は捨てる
	constexpr nox::int32 kMaxDelayedTickCount = 4;

	/// @brief Worldを作り、終了を頼まれるまで、経った実時間の分だけtickを進める
	void RunWorld(const std::atomic_bool& is_exit_requested)
	{
		nox::World world;
		world.Init();

		std::chrono::steady_clock::time_point next_tick_time = std::chrono::steady_clock::now();

		while (is_exit_requested.load(std::memory_order_acquire) == false)
		{
			const std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now();
			if (now < next_tick_time)
			{
				nox::Thread::Sleep(1);
				continue;
			}

			world.Update();
			next_tick_time = std::max(next_tick_time + kTickDuration, now - (kTickDuration * kMaxDelayedTickCount));
		}
	}
}

nox::int32 nox::EntryPoint(const std::span<const nox::char16* const> args)
{
	//	runtime開始を通知
	NOX_INFO_LINE(nox::log_id::CoreCommon, u"================================");
	NOX_INFO_LINE(nox::log_id::CoreCommon, u"=== NOX ENGINE RUNTIME START ===");
	NOX_INFO_LINE(nox::log_id::CoreCommon, u"================================\n\n");

	std::setlocale(LC_CTYPE, "");

	//	メモリリークチェック
	_CrtSetDbgFlag(_CRTDBG_ALLOC_MEM_DF | _CRTDBG_LEAK_CHECK_DF);

	nox::memory::Initialize(std::numeric_limits<nox::int32>::max(), true);

	nox::reflection::Initialize();

	nox::os::Initialize(args);

	{
		nox::World::GlobalInitialize();

		//	ウィンドウの生成とメッセージの処理はこのスレッドで行う (nox::os::Update) ので、Worldは別のスレッドで動かす
		std::atomic_bool is_exit_requested = false;
		nox::Thread game_thread;
		game_thread.SetThreadName(u"Game");
		game_thread.Dispatch([&is_exit_requested]() { RunWorld(is_exit_requested); });

		while (nox::os::Update())
		{
			nox::Thread::Sleep(1);
		}

		is_exit_requested.store(true, std::memory_order_release);
		game_thread.Wait();

		nox::World::GlobalTerminate();
	}

	nox::os::Finalize();

	nox::reflection::Finalize();

	nox::memory::ReleaseBootMemory();
	nox::memory::CheckMemoryLeak();
	nox::memory::Finialize();

	nox::debug::DetachLogHandler();
	return 0;
}
