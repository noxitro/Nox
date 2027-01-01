//	Copyright (c) 2023-2026 noxitro
//	SPDX-License-Identifier: MIT

///	@file	intrusive_ptr_test.cpp
///	@brief	nox::IntrusivePtr が、作る・コピー・ムーブ・代入・Reset・破棄のどれでも参照の数を合わせることの検証。

#include "pch.h"
#include "../intrusive_ptr.h"

namespace
{
	/// @brief 参照の数を覚えるだけの型。0 になった回数も数える
	struct Counted
	{
		int count = 0;
		int zero_count = 0;
	};

	struct DerivedCounted : Counted
	{
	};

	void IntrusivePtrAddReference(Counted& v)noexcept
	{
		++v.count;
	}

	void IntrusivePtrReleaseReference(Counted& v)noexcept
	{
		if (--v.count == 0)
		{
			++v.zero_count;
		}
	}
}

//	生ポインタの型が T* でも派生型でも、同じように 1 つ増やす
TEST(IntrusivePtrTest, RawPointerAddsReference)
{
	Counted base;
	DerivedCounted derived;
	{
		const nox::IntrusivePtr<Counted> from_base(&base);
		const nox::IntrusivePtr<Counted> from_derived(&derived);
		EXPECT_EQ(base.count, 1);
		EXPECT_EQ(derived.count, 1);

		const nox::IntrusivePtr<Counted> copied(from_base);
		EXPECT_EQ(base.count, 2);
	}
	EXPECT_EQ(base.count, 0);
	EXPECT_EQ(base.zero_count, 1);
	EXPECT_EQ(derived.count, 0);
}

//	空のものを、作る・コピー・ムーブ・代入しても、null に触らない
TEST(IntrusivePtrTest, EmptyPointersAreSafe)
{
	const nox::IntrusivePtr<DerivedCounted> empty;
	const nox::IntrusivePtr<DerivedCounted> copied(empty);
	const nox::IntrusivePtr<Counted> converted(empty);
	const nox::IntrusivePtr<Counted> from_null(static_cast<Counted*>(nullptr));
	const nox::IntrusivePtr<Counted> from_derived_null(static_cast<DerivedCounted*>(nullptr));
	EXPECT_EQ(copied.Get(), nullptr);
	EXPECT_EQ(converted.Get(), nullptr);
	EXPECT_EQ(from_null.Get(), nullptr);
	EXPECT_EQ(from_derived_null.Get(), nullptr);

	nox::IntrusivePtr<Counted> assigned;
	assigned = converted;
	assigned = empty;
	assigned = nox::IntrusivePtr<Counted>();
	assigned.Reset();
	EXPECT_EQ(assigned.Get(), nullptr);
}

//	コピーの代入は、新しいものを 1 つ増やし、それまで指していたものを 1 つ減らす
TEST(IntrusivePtrTest, CopyAssignmentReleasesPrevious)
{
	Counted first;
	Counted second;
	DerivedCounted third;
	{
		const nox::IntrusivePtr<Counted> second_owner(&second);
		const nox::IntrusivePtr<DerivedCounted> third_owner(&third);

		nox::IntrusivePtr<Counted> ptr(&first);
		ptr = second_owner;
		EXPECT_EQ(first.count, 0);
		EXPECT_EQ(second.count, 2);

		ptr = third_owner;
		EXPECT_EQ(second.count, 1);
		EXPECT_EQ(third.count, 2);

		ptr = nox::IntrusivePtr<Counted>();
		EXPECT_EQ(third.count, 1);
	}
	EXPECT_EQ(first.count, 0);
	EXPECT_EQ(second.count, 0);
	EXPECT_EQ(third.count, 0);
}

//	ムーブは数を変えず、代入ではそれまで指していたものだけを減らす
TEST(IntrusivePtrTest, MoveTransfersReference)
{
	Counted first;
	Counted second;
	DerivedCounted third;
	{
		nox::IntrusivePtr<Counted> source(&second);
		nox::IntrusivePtr<Counted> moved(std::move(source));
		EXPECT_EQ(source.Get(), nullptr);
		EXPECT_EQ(second.count, 1);

		nox::IntrusivePtr<Counted> ptr(&first);
		ptr = std::move(moved);
		EXPECT_EQ(moved.Get(), nullptr);
		EXPECT_EQ(ptr.Get(), &second);
		EXPECT_EQ(first.count, 0);
		EXPECT_EQ(second.count, 1);

		nox::IntrusivePtr<DerivedCounted> derived(&third);
		ptr = std::move(derived);
		EXPECT_EQ(derived.Get(), nullptr);
		EXPECT_EQ(second.count, 0);
		EXPECT_EQ(third.count, 1);
	}
	EXPECT_EQ(third.count, 0);
}

//	自分自身を代入しても、指し直しても、途中で 0 にならない
TEST(IntrusivePtrTest, SelfAssignmentKeepsReference)
{
	Counted counted;
	{
		nox::IntrusivePtr<Counted> ptr(&counted);
		nox::IntrusivePtr<Counted>& same = ptr;

		ptr = same;
		EXPECT_EQ(counted.count, 1);

		ptr = std::move(same);
		EXPECT_EQ(ptr.Get(), &counted);
		EXPECT_EQ(counted.count, 1);

		ptr.Reset(ptr.Get());
		EXPECT_EQ(counted.count, 1);
		EXPECT_EQ(counted.zero_count, 0);
	}
	EXPECT_EQ(counted.count, 0);
	EXPECT_EQ(counted.zero_count, 1);
}
