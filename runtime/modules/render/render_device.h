//	Copyright (c) 2023-2026 noxitro
//	SPDX-License-Identifier: MIT

///	@file	render_device.h
///	@brief	バックエンドに依存しない描画デバイスのインターフェイス
#pragma once

namespace nox::render
{
	class RenderDeviceBase {};

	template<class T>
	class RenderDevice : public nox::render::RenderDeviceBase
	{
	public:
		inline constexpr RenderDevice()noexcept
		{
			static_assert(std::is_polymorphic_v<T> == false, "RenderDevice<T> はポリモーフィックであってはいけません");
		}
	};
}