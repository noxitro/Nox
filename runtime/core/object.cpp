//	Copyright (c) 2023-2026 noxitro
//	SPDX-License-Identifier: MIT

///	@file	object.cpp
///	@brief	object
#include	"pch.h"
#include	"object.h"

#include	"garbage_collector.h"

nox::U8String	nox::Object::ToString()const
{
	//	1024文字のバッファを確保
	std::array<nox::char8, 1024> buffer = {U'\0'};
	return this->ToString(buffer);
}

nox::U8StringView	nox::Object::ToString(std::span<nox::char8> dest_buffer)const
{
	const nox::reflection::Type& type = this->GetType();
	auto class_info = nox::reflection::FindClassInfo(type);

	//	クラス情報が見つからない場合はコンパイル時の型名を返す
	if (class_info == nullptr)
	{
		return {};
//		return nox::unicode::ConvertU16String(type.GetTypeName(), dest_buffer);
	}

	return {};
}

void nox::Object::AddRef()noexcept
{
	NOX_ASSERT(nox::memory::IsHeapPtr(this), u8"Object is not allocated on the heap");
	[[maybe_unused]] const nox::int32 previous = this->ref_count_.fetch_add(kRefCountOne, std::memory_order_relaxed);
	NOX_ASSERT(previous >= 0, u8"破棄が決まったObjectを参照しようとしました");
}

void nox::Object::Release()noexcept
{
	NOX_ASSERT(nox::memory::IsHeapPtr(this), u8"Object is not allocated on the heap");

	nox::int32 current = this->ref_count_.load(std::memory_order_relaxed);
	nox::int32 next;
	do
	{
		NOX_ASSERT(current >= kRefCountOne, u8"参照していないObjectを手放そうとしました");

		//	最後の1つで、まだ登録されていなければ、登録済みの印を付ける。付けられたスレッドだけが登録する
		next = current == kRefCountOne ? kRefCountRegistered : current - kRefCountOne;
	} while (this->ref_count_.compare_exchange_weak(current, next, std::memory_order_acq_rel, std::memory_order_relaxed) == false);

	if (current == kRefCountOne)
	{
		nox::services::GarbageCollector::Register(*this);
	}
}

bool nox::Object::TryBeginDestroy()noexcept
{
	nox::int32 current = this->ref_count_.load(std::memory_order_relaxed);
	nox::int32 next;
	do
	{
		NOX_ASSERT((current & kRefCountRegistered) != 0 && current > 0, u8"GarbageCollectorに登録されていないObjectです");

		next = current == kRefCountRegistered ? kRefCountDestroying : current - kRefCountRegistered;
	} while (this->ref_count_.compare_exchange_weak(current, next, std::memory_order_acq_rel, std::memory_order_relaxed) == false);

	return next == kRefCountDestroying;
}