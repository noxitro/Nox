//	Copyright (c) 2023-2026 noxitro
//	SPDX-License-Identifier: MIT

///	@file	garbage_collector_test.cpp
///	@brief	参照が無くなった nox::Object を、GarbageCollector がちょうど 1 度だけ破棄することの検証。
#include	"pch.h"

#include	"world_test_module.h"

namespace
{
	///	@brief	破棄された回数を数える Object
	class Tracked final : public nox::Object
	{
		NOX_DECLARE_OBJECT(Tracked, nox::Object);
	public:
		explicit Tracked(std::atomic<nox::int32>& destroy_count)noexcept : destroy_count_(destroy_count) {}
		~Tracked()override { destroy_count_.fetch_add(1); }

		nox::IntrusivePtr<nox::Object> child;
	private:
		std::atomic<nox::int32>& destroy_count_;
	};

	using CollectorModule = nox::test::ModuleOf<nox::services::GarbageCollector>;

	///	@brief	thread_count 個の処理を、そろえて始める。最後の番号の処理だけは、呼んだスレッドで動かす。全部終わるまで戻らない
	template<class Function>
	void RunTogether(const nox::int32 thread_count, const Function& function)
	{
		std::atomic<nox::int32> ready_count = 0;
		const auto run = [&](const nox::int32 thread_index)
			{
				ready_count.fetch_add(1);
				while (ready_count.load() < thread_count)
				{
					std::this_thread::yield();
				}
				function(thread_index);
			};

		std::vector<std::jthread> threads;
		for (nox::int32 i = 0; i + 1 < thread_count; ++i)
		{
			threads.emplace_back(run, i);
		}
		run(thread_count - 1);
	}
}

///	@brief	手放した後の最初の Update では残し、次の Update で破棄する。
TEST(GarbageCollector, DestroysOnSecondUpdateAfterRelease)
{
	std::atomic<nox::int32> destroy_count = 0;
	nox::World world;
	world.Init<CollectorModule>();

	nox::IntrusivePtr<nox::Object> ptr(new Tracked(destroy_count));
	nox::IntrusivePtr<nox::Object> copied = ptr;
	world.Update();
	world.Update();
	EXPECT_EQ(destroy_count, 0);

	ptr.Reset();
	world.Update();
	world.Update();
	EXPECT_EQ(destroy_count, 0) << "参照が残っているのに破棄された";

	copied.Reset();
	EXPECT_EQ(destroy_count, 0);
	world.Update();
	EXPECT_EQ(destroy_count, 0);
	world.Update();
	EXPECT_EQ(destroy_count, 1);
	world.Update();
	EXPECT_EQ(destroy_count, 1);
}

///	@brief	破棄を待つ間に生ポインタからまた参照されたら残し、次に手放されたときに 1 度だけ破棄する。
TEST(GarbageCollector, KeepsObjectReferencedAgain)
{
	//	また参照するまでに Update を何回挟んでも、同じ結果になる
	for (nox::int32 update_count = 0; update_count < 2; ++update_count)
	{
		std::atomic<nox::int32> destroy_count = 0;
		nox::World world;
		world.Init<CollectorModule>();

		Tracked* const object = new Tracked(destroy_count);
		nox::IntrusivePtr<nox::Object> ptr(object);
		ptr.Reset();
		for (nox::int32 i = 0; i < update_count; ++i)
		{
			world.Update();
		}

		ptr.Reset(object);
		for (nox::int32 i = 0; i < 4; ++i)
		{
			world.Update();
		}
		EXPECT_EQ(destroy_count, 0) << "また参照されたのに破棄された";

		ptr.Reset();
		for (nox::int32 i = 0; i < 4; ++i)
		{
			world.Update();
		}
		EXPECT_EQ(destroy_count, 1);
	}
}

///	@brief	同じフレームの中で手放すのと参照するのを繰り返しても、登録は 1 度で、破棄も 1 度。
TEST(GarbageCollector, RepeatedReleaseDestroysOnce)
{
	std::atomic<nox::int32> destroy_count = 0;
	nox::World world;
	world.Init<CollectorModule>();

	Tracked* const object = new Tracked(destroy_count);
	for (nox::int32 i = 0; i < 5; ++i)
	{
		const nox::IntrusivePtr<nox::Object> ptr(object);
	}

	for (nox::int32 i = 0; i < 4; ++i)
	{
		world.Update();
	}
	EXPECT_EQ(destroy_count, 1);
}

///	@brief	破棄した Object が持っていた参照も、順に破棄される。
TEST(GarbageCollector, DestroysChildrenAfterParent)
{
	std::atomic<nox::int32> parent_count = 0;
	std::atomic<nox::int32> child_count = 0;
	nox::World world;
	world.Init<CollectorModule>();

	{
		Tracked* const parent = new Tracked(parent_count);
		const nox::IntrusivePtr<nox::Object> ptr(parent);
		parent->child.Reset(new Tracked(child_count));
	}

	world.Update();
	world.Update();
	EXPECT_EQ(parent_count, 1);
	EXPECT_EQ(child_count, 0);
	world.Update();
	EXPECT_EQ(child_count, 1);
}

///	@brief	Terminate は、待っているものを子まで全部破棄する。その後に手放されたものは、その場で破棄する。
TEST(GarbageCollector, TerminateLeavesNothingBehind)
{
	std::atomic<nox::int32> pending_count = 0;
	std::atomic<nox::int32> child_count = 0;
	std::atomic<nox::int32> outliving_count = 0;
	nox::IntrusivePtr<nox::Object> outliving;
	{
		nox::World world;
		world.Init<CollectorModule>();

		outliving.Reset(new Tracked(outliving_count));

		Tracked* const parent = new Tracked(pending_count);
		const nox::IntrusivePtr<nox::Object> ptr(parent);
		parent->child.Reset(new Tracked(child_count));
	}
	EXPECT_EQ(pending_count, 1);
	EXPECT_EQ(child_count, 1);
	EXPECT_EQ(outliving_count, 0) << "まだ参照されているのに破棄された";

	outliving.Reset();
	EXPECT_EQ(outliving_count, 1);
}

///	@brief	Init の前に手放されたものは、その場で、持っていた子も一緒に破棄する。
TEST(GarbageCollector, ReleaseWithoutCollectorDestroysImmediately)
{
	std::atomic<nox::int32> parent_count = 0;
	std::atomic<nox::int32> child_count = 0;

	Tracked* const parent = new Tracked(parent_count);
	nox::IntrusivePtr<nox::Object> ptr(parent);
	parent->child.Reset(new Tracked(child_count));

	ptr.Reset();
	EXPECT_EQ(parent_count, 1);
	EXPECT_EQ(child_count, 1);
}

///	@brief	破棄を続けても、一覧の領域は使い回されて、確保が増えない。
TEST(GarbageCollector, UpdateDoesNotAllocateAfterWarmUp)
{
	std::atomic<nox::int32> destroy_count = 0;
	nox::World world;
	world.Init<CollectorModule>();

	Tracked* const object = new Tracked(destroy_count);
	const auto release_and_update = [&]()
		{
			nox::IntrusivePtr<nox::Object> ptr(object);
			ptr.Reset();
			world.Update();
		};

	//	1 フレームおきに参照し直して、破棄はさせずに、登録と一覧の入れ替えだけを繰り返す
	nox::IntrusivePtr<nox::Object> keep_alive;
	for (nox::int32 i = 0; i < 4; ++i)
	{
		release_and_update();
		keep_alive.Reset(object);
		world.Update();
		keep_alive.Reset();
	}

	const nox::uint64 before = nox::memory::GetAllocationCounters().allocate_count;
	for (nox::int32 i = 0; i < 100; ++i)
	{
		release_and_update();
		keep_alive.Reset(object);
		world.Update();
		keep_alive.Reset();
	}
	EXPECT_EQ(nox::memory::GetAllocationCounters().allocate_count, before);
	EXPECT_EQ(destroy_count, 0);
}

///	@brief	複数のスレッドが同時に手放しても、その間に Update が動いていても、1 つにつき 1 度だけ破棄する。
TEST(GarbageCollector, ConcurrentReleaseDestroysOnce)
{
	static constexpr nox::int32 kThreadCount = 4;
	static constexpr nox::int32 kObjectCount = 200;

	std::vector<std::atomic<nox::int32>> destroy_counts(kObjectCount);
	nox::World world;
	world.Init<CollectorModule>();

	std::vector<std::vector<nox::IntrusivePtr<nox::Object>>> owners(kThreadCount);
	for (std::atomic<nox::int32>& destroy_count : destroy_counts)
	{
		const nox::IntrusivePtr<nox::Object> object(new Tracked(destroy_count));
		for (std::vector<nox::IntrusivePtr<nox::Object>>& owner : owners)
		{
			owner.emplace_back(object);
		}
	}

	RunTogether(kThreadCount + 1, [&owners, &world](const nox::int32 thread_index)
		{
			if (thread_index == kThreadCount)
			{
				for (nox::int32 i = 0; i < 50; ++i)
				{
					world.Update();
				}
				return;
			}

			for (nox::IntrusivePtr<nox::Object>& ptr : owners[thread_index])
			{
				const nox::IntrusivePtr<nox::Object> copied = ptr;
				ptr.Reset();
			}
		});

	world.Update();
	world.Update();
	for (const std::atomic<nox::int32>& destroy_count : destroy_counts)
	{
		EXPECT_EQ(destroy_count.load(), 1);
	}
}

///	@brief	複数のスレッドが、生ポインタから参照し直して手放すのを同時に繰り返しても、登録は 1 度で、破棄も 1 度。
TEST(GarbageCollector, ConcurrentReReferenceRegistersOnce)
{
	static constexpr nox::int32 kThreadCount = 4;
	static constexpr nox::int32 kRepeatCount = 2000;

	std::atomic<nox::int32> destroy_count = 0;
	nox::World world;
	world.Init<CollectorModule>();

	//	登録された後も、Update を呼ぶまでは破棄されないので、生ポインタから参照し直してよい
	Tracked* const object = new Tracked(destroy_count);
	RunTogether(kThreadCount, [object](nox::int32)
		{
			for (nox::int32 i = 0; i < kRepeatCount; ++i)
			{
				const nox::IntrusivePtr<nox::Object> ptr(object);
			}
		});
	EXPECT_EQ(destroy_count, 0);

	for (nox::int32 i = 0; i < 4; ++i)
	{
		world.Update();
	}
	EXPECT_EQ(destroy_count, 1);
}

///	@brief	Terminate と同時にほかのスレッドが手放しても、持っていた子まで、漏れずに 1 度だけ破棄する。
TEST(GarbageCollector, ReleaseDuringTerminateDestroysOnce)
{
	static constexpr nox::int32 kReleaseThreadCount = 3;
	static constexpr nox::int32 kObjectCount = 100;

	//	重なる所が毎回変わるので、何度か繰り返す
	for (nox::int32 round = 0; round < 20; ++round)
	{
		std::vector<std::atomic<nox::int32>> destroy_counts(kReleaseThreadCount * kObjectCount);
		std::vector<std::atomic<nox::int32>> child_destroy_counts(destroy_counts.size());
		std::vector<std::vector<nox::IntrusivePtr<nox::Object>>> owners(kReleaseThreadCount);
		std::optional<nox::World> world(std::in_place);
		world->Init<CollectorModule>();
		for (nox::int32 i = 0; i < kReleaseThreadCount * kObjectCount; ++i)
		{
			Tracked* const object = new Tracked(destroy_counts[i]);
			object->child.Reset(new Tracked(child_destroy_counts[i]));
			owners[i % kReleaseThreadCount].emplace_back(object);
		}

		RunTogether(kReleaseThreadCount + 1, [&owners, &world](const nox::int32 thread_index)
			{
				if (thread_index == kReleaseThreadCount)
				{
					world.reset();
					return;
				}

				for (nox::IntrusivePtr<nox::Object>& ptr : owners[thread_index])
				{
					ptr.Reset();
				}
			});

		for (nox::int32 i = 0; i < kReleaseThreadCount * kObjectCount; ++i)
		{
			EXPECT_EQ(destroy_counts[i].load(), 1);
			EXPECT_EQ(child_destroy_counts[i].load(), 1);
		}
	}
}
