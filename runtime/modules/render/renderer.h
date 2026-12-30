//	Copyright (c) 2023-2026 noxitro
//	SPDX-License-Identifier: MIT

///	@file	renderer.h
///	@brief	renderer
#pragma once

namespace nox::render
{
	class RenderDeviceBase;
}

namespace nox::render::services
{
	class Renderer final : public nox::Service<Renderer>
	{
		NOX_ECS_DECLARE_VERIFY(Renderer);
	public:
		Renderer();
		~Renderer();

	private:
		void Init();
		void Update();
		void Terminate();

	public:
		static constexpr PhaseInit kPhaseInit{ &Renderer::Init };
		static constexpr PhaseUpdate kPhaseUpdate{ &Renderer::Update };
		static constexpr PhaseTerminate kPhaseTerminate{ &Renderer::Terminate };

		static const nox::NodeDescriptor& GetNodeDescriptor()noexcept;

	private:
		template<class T>
		T& Device()const noexcept;

	private:
		nox::render::RenderDeviceBase*const device_;
	};
}