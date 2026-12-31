// Copyright (c) 2023-2026 noxitro
// SPDX-License-Identifier: MIT

#pragma once
#include	"memory_definition.h"

namespace nox::memory
{
	namespace detail
	{
		void* AllocateStlAllocateAdapter(size_t size)noexcept;
		void DeallocateStlAllocateAdapter(void* ptr, size_t num)noexcept;
	}

	/// @brief  STLアロケータアダプタ
	/// @tparam T 確保する型
	template<class T>
	class StlAllocateAdapter final
	{
	public:
		/// @brief 確保する型
		using value_type = T;

	public:
		// デフォルトコンストラクタ、コピーコンストラクタ、ムーブコンストラクタ
		inline	constexpr StlAllocateAdapter()noexcept {}
		inline	constexpr StlAllocateAdapter(const StlAllocateAdapter&)noexcept {}
		inline	constexpr StlAllocateAdapter(StlAllocateAdapter&&)noexcept {}
		inline ~StlAllocateAdapter()noexcept = default;

		// 別のテンプレート実引数から生成するためのコンストラクタ
		template <typename U>
		inline	constexpr explicit StlAllocateAdapter(const StlAllocateAdapter<U>&)noexcept {}
		
		template <typename U>
		inline	constexpr explicit StlAllocateAdapter(StlAllocateAdapter<U>&&)noexcept {}

		/// @brief 状態を持たないので、どれも同じヒープを指す。コンテナのswapなどが使う
		template <typename U>
		[[nodiscard]] inline	constexpr bool operator==(const StlAllocateAdapter<U>&)const noexcept { return true; }

		/**
		 * @brief メモリ領域を確保
		 * @param num 個数
		 * @return アドレス
		*/
		inline T* allocate(const size_t num)noexcept
		{
			return static_cast<T*>(nox::memory::detail::AllocateStlAllocateAdapter(sizeof(T) * num));
		}

		/**
		 * @brief メモリ領域を解放
		 * @param ptr 解放アドレス
		 * @param num 個数
		*/
		inline void deallocate(T* const ptr, const size_t num)noexcept
		{
			nox::memory::detail::DeallocateStlAllocateAdapter(ptr, num);
		}
	};
}