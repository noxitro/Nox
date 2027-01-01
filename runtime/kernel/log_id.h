//	Copyright (c) 2023-2026 noxitro
//	SPDX-License-Identifier: MIT

///	@file	log_id.h
///	@brief	log_id
#pragma once
#include	"log_trace.h"

namespace nox::log_id
{
	inline constexpr nox::log_id::LogId kKernel{ u8"Kernel" };
	inline constexpr nox::log_id::LogId kMemory{ u8"Memory" };
	inline constexpr nox::log_id::LogId kOS{ u8"OS" };
	inline constexpr nox::log_id::LogId kReflection{ u8"Reflection" };
}