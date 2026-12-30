//	Copyright (c) 2023-2026 noxitro
//	SPDX-License-Identifier: MIT

///	@file	definition_dx12.h
///	@brief	definition_dx12
#pragma once
#include	"sdk_dx12.h"

namespace nox::render::detail
{
	namespace
	{
		template<class Pair, size_t N>
		consteval bool IsDuplicateKey(const std::array<Pair, N>& arr) noexcept
		{
			for (size_t i = 0; i < N; ++i)
			{
				for (size_t j = i + 1; j < N; ++j)
				{
					if (arr[i].first == arr[j].first)
					{
						return true;
					}
				}
			}
			return false;
		}
	}

	[[nodiscard]] inline constexpr ::D3D12_HEAP_TYPE ToNative(const nox::render::HeapType v)noexcept
	{
		switch (v)
		{
		case nox::render::HeapType::Default:	return ::D3D12_HEAP_TYPE_DEFAULT;
		case nox::render::HeapType::Upload:	return ::D3D12_HEAP_TYPE_UPLOAD;
		case nox::render::HeapType::Readback:	return ::D3D12_HEAP_TYPE_READBACK;
		case nox::render::HeapType::Custom:	return ::D3D12_HEAP_TYPE_CUSTOM;
		case nox::render::HeapType::GpuUpload:	return ::D3D12_HEAP_TYPE_UPLOAD;
		default:
			NOX_ASSERT(false, u8"Invalid HeapType");
			return ::D3D12_HEAP_TYPE_DEFAULT;
		}
	}

	[[nodiscard]] inline constexpr ::D3D12_RESOURCE_STATES ToNative(const nox::render::BindFlag v)noexcept
	{
		switch (v)
		{
		case nox::render::BindFlag::VertexBuffer:	return ::D3D12_RESOURCE_STATE_VERTEX_AND_CONSTANT_BUFFER;
		case nox::render::BindFlag::IndexBuffer:	return ::D3D12_RESOURCE_STATE_INDEX_BUFFER;
		case nox::render::BindFlag::ConstantBuffer:	return ::D3D12_RESOURCE_STATE_VERTEX_AND_CONSTANT_BUFFER;
		case nox::render::BindFlag::ShaderResource:	return ::D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE | ::D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE;
		case nox::render::BindFlag::StreamOutput:	return ::D3D12_RESOURCE_STATE_STREAM_OUT;
		case nox::render::BindFlag::RenderTarget:	return ::D3D12_RESOURCE_STATE_RENDER_TARGET;
		case nox::render::BindFlag::DepthStencil:	return ::D3D12_RESOURCE_STATE_DEPTH_WRITE;
		case nox::render::BindFlag::UnorderedAccess:	return ::D3D12_RESOURCE_STATE_UNORDERED_ACCESS;
		default:
			NOX_ASSERT(false, u8"Invalid BindFlag");
			return ::D3D12_RESOURCE_STATE_COMMON;
		}
	}


}