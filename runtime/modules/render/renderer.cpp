//	Copyright (c) 2023-2026 noxitro
//	SPDX-License-Identifier: MIT

///	@file	renderer.cpp
///	@brief	renderer
#include	"pch.h"
#include	"renderer.h"

#include	"render_device.h"
#include	"definition.h"

#if NOX_RENDER_DX12
#include	"detail/device_dx12.h"
#endif // NOX_RENDER_DX12

namespace nox::render
{
	namespace
	{
		using Device =
#if NOX_RENDER_DX12
			nox::render::detail::DeviceDX12;
#else
			void;
#endif // NOX_RENDER_DX12
	}
}

template<>
inline nox::render::Device& nox::render::services::Renderer::Device()const noexcept
{
	return *static_cast<nox::render::Device*>(device_);
}

nox::render::services::Renderer::Renderer():
	device_(new nox::render::Device())
{
}

nox::render::services::Renderer::~Renderer()
{
	//	基底は仮想デストラクタを持たないので、実際の型で破棄する
	delete &Device<nox::render::Device>();
}

void nox::render::services::Renderer::Init()
{
}

void nox::render::services::Renderer::Update()
{
}

void nox::render::services::Renderer::Terminate()
{

}

const nox::NodeDescriptor& nox::render::services::Renderer::GetNodeDescriptor()noexcept
{
	return node_descriptor_v<
		Register<kPhaseInit>,
		Register<kPhaseUpdate>,
		Register<kPhaseTerminate>
	>;
}