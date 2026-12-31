//	Copyright (c) 2023-2026 noxitro
//	SPDX-License-Identifier: MIT

///	@file	object.h
///	@brief	object
#pragma once
#include	"object_definition.h"

namespace nox
{
	namespace detail
	{
		struct ObjectImpl;
	}

	/// @brief 基底オブジェクト
	class alignas(16) Object : public ::nox::reflection::ReflectionObject
	{
		NOX_DECLARE_OBJECT_ROOT(Object);
		friend struct ::nox::detail::ObjectImpl;
		//	tagged pointerのビット定義 16bytesアラインメントのため下位4ビットが使用可能
		static constexpr nox::uint8 kTaggedPointerBitHeap = 0b0001;
		static constexpr nox::uint8 kTaggedPointerGC = 0b0010;
		static constexpr nox::uint8 kTaggedPointerReserved1 = 0b0100;
		static constexpr nox::uint8 kTaggedPointerReserved2 = 0b1000;
	public:
		constexpr Object() noexcept {}
		virtual constexpr ~Object() override {}

		inline constexpr bool IsHeap()const noexcept
		{
			return TestTaggedPointerBit(kTaggedPointerBitHeap);
		}

		inline constexpr bool IsGC()const noexcept
		{
			return TestTaggedPointerBit(kTaggedPointerGC);
		}

		/// @brief 文字列化　動的メモリ確保
		/// @return 
		nox::U8String	ToString()const;

		/// @brief 文字列化　バッファ指定
		virtual ::nox::U8StringView	ToString(std::span<::nox::char8> dest_buffer)const;

		inline static void* operator new (std::size_t size)
		{
			return nox::memory::Allocate(size, nox::memory::InstanceType::Object);
		}

		inline static void operator delete(void* ptr) noexcept
		{
			nox::memory::Deallocate(ptr);
		}

		inline static void* operator new(std::size_t size, std::align_val_t align)
		{
			return nox::memory::Allocate(size, static_cast<std::size_t>(align), nox::memory::InstanceType::Object);
		}

		inline static void* operator new(std::size_t, void* ptr) noexcept
		{
			return ptr;
		}

		inline static void operator delete(void* ptr, std::align_val_t align) noexcept
		{
			nox::memory::Deallocate(ptr, static_cast<std::size_t>(align));
		}

		/// @brief 配列の new はサポートしない
		static void* operator new[](std::size_t size) = delete;
		static void operator delete[]([[maybe_unused]] void* ptr) noexcept = delete;
		static void operator delete([[maybe_unused]] void*, [[maybe_unused]] void*) noexcept = delete;
		static void* operator new[]([[maybe_unused]] std::size_t, [[maybe_unused]] std::align_val_t) = delete;
		static void operator delete[]([[maybe_unused]] void*, [[maybe_unused]] std::align_val_t) noexcept = delete;
		static void* operator new([[maybe_unused]] std::size_t, [[maybe_unused]] const std::nothrow_t&) noexcept = delete;
		static void operator delete([[maybe_unused]] void*, [[maybe_unused]] const std::nothrow_t&) noexcept = delete;
		static void* operator new[]([[maybe_unused]] std::size_t, [[maybe_unused]] const std::nothrow_t&) noexcept = delete;
		static void operator delete[]([[maybe_unused]] void*, [[maybe_unused]] const std::nothrow_t&) noexcept = delete;
		static void* operator new([[maybe_unused]] std::size_t, [[maybe_unused]] std::align_val_t, [[maybe_unused]] const std::nothrow_t&) noexcept = delete;
		static void operator delete([[maybe_unused]] void*, [[maybe_unused]] std::align_val_t, [[maybe_unused]] const std::nothrow_t&) noexcept = delete;
		static void* operator new[]([[maybe_unused]] std::size_t, [[maybe_unused]] std::align_val_t, [[maybe_unused]] const std::nothrow_t&) noexcept = delete;
		static void operator delete[]([[maybe_unused]] void*, [[maybe_unused]] std::align_val_t, [[maybe_unused]] const std::nothrow_t&) noexcept = delete;
	protected:
		inline	std::span<void(*)()> GetVTable()const noexcept { return ::nox::util::GetVTable(this); }

	private:
		void AddRef()noexcept;
		void Release()noexcept;
		bool TryBeginDestroy()noexcept;

		inline constexpr bool TestTaggedPointerBit(const nox::uint8 bit)const noexcept
		{
			return (reinterpret_cast<std::uintptr_t>(this) & bit) == bit;
		}

	private:
		//	ref_count_の中身。最下位ビットがGarbageCollectorに登録済みの印で、残りが参照の数
		//	「最後の参照が無くなった」と「登録する」を1回の書き換えで決めるので、同時に手放しても登録は1度だけになる
		static constexpr nox::int32 kRefCountRegistered = 1;
		static constexpr nox::int32 kRefCountOne = 2;
		//	破棄が決まった印。ここからは参照できない
		static constexpr nox::int32 kRefCountDestroying = std::numeric_limits<nox::int32>::min();

		NOX_ATTR(nox::reflection::attr::IgnoreReflection())
		std::atomic_int32_t ref_count_{ 0 };
	};

	namespace detail
	{
		struct ObjectImpl
		{
			static inline void AddRef(Object& v)noexcept
			{
				v.AddRef();
			}

			static inline void Release(Object& v)noexcept
			{
				v.Release();
			}

			/// @brief	GarbageCollectorに登録されたObjectを、破棄してよいかを決める
			/// @return	参照が無いままならtrue。以後は参照できないので、呼び出し側が破棄する。
			///			登録の後にまた参照されていたら、登録を解いてfalseを返す (次に手放されたときに登録し直される)
			static inline bool TryBeginDestroy(Object& v)noexcept
			{
				return v.TryBeginDestroy();
			}
		};
	}

	inline void IntrusivePtrAddReference(::nox::Object& v)noexcept
	{
		nox::detail::ObjectImpl::AddRef(v);
	}

	inline void IntrusivePtrReleaseReference(::nox::Object& v)noexcept
	{
		nox::detail::ObjectImpl::Release(v);
	}
}