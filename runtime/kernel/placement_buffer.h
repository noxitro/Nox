//	Copyright (c) 2023-2027 noxitro
//	SPDX-License-Identifier: MIT

///	@file	placement_buffer.h
///	@brief	placement_buffer
#pragma once
#include	<array>
#include	<memory>
#include	<cstddef>
#include	<concepts>
#include	<type_traits>
#include	<utility>

namespace nox
{
	template<class T, size_t _Size = sizeof(T), size_t _AlignSize = alignof(T)> requires (sizeof(T) <= _Size)
		class PlacementBuffer final
	{
	public:
		inline constexpr PlacementBuffer()noexcept :
			ptr_(nullptr)
		{
		}
		//	置いたものは自分の中にあるので、コピーもムーブもできない
		PlacementBuffer(const PlacementBuffer&) = delete;
		PlacementBuffer& operator=(const PlacementBuffer&) = delete;
		inline constexpr ~PlacementBuffer()noexcept
		{
			Reset();
		}

		inline void Reset() noexcept
		{
			if (ptr_ != nullptr)
			{
				std::destroy_at(ptr_);
				ptr_ = nullptr;
			}
		}

		/// @brief	前に置いたものを破棄してから、新しく置く
		/// @tparam	U 置く型。Tか、Tの派生型
		template<class U = T, class... Args> requires(std::same_as<U, T> || std::derived_from<U, T>)
		inline constexpr U& Emplace(Args&&... args) noexcept
		{
			static_assert(sizeof(U) <= _Size, "バッファに収まりません");
			static_assert(alignof(U) <= _AlignSize, "バッファのアラインメントが足りません");
			static_assert(std::same_as<U, T> || std::has_virtual_destructor_v<T>, "派生型を置くなら、Tのデストラクタを仮想にしてください");
			Reset();

			U* const object = std::construct_at(reinterpret_cast<U*>(buffer_.data()), std::forward<Args>(args)...);
			ptr_ = object;
			return *object;
		}

		inline constexpr operator T* () noexcept { return ptr_; }
		inline constexpr operator const T* ()const noexcept { return ptr_; }
		inline constexpr T* operator->() noexcept { return ptr_; }
		inline constexpr const T* operator->()const noexcept { return ptr_; }
		inline constexpr T* Get() noexcept { return ptr_; }
		inline constexpr const T* Get()const noexcept { return ptr_; }
	private:
		T* ptr_;
		alignas(_AlignSize) std::array<std::byte, _Size> buffer_;
	};
}