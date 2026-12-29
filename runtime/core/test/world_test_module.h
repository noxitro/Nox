//	Copyright (c) 2023-2026 noxitro
//	SPDX-License-Identifier: MIT

///	@file	world_test_module.h
///	@brief	テストで使う型だけを登録するmodule
#pragma once

namespace nox::test
{
	///	@brief	World::Init<ModuleOf<A, B>>() のように、並べた型だけを登録する
	template<class... Types>
	class ModuleOf final : public nox::EngineModule
	{
		NOX_DECLARE_OBJECT(ModuleOf, nox::EngineModule);
	public:
		void Register(nox::WorldRegistery& registery)const override
		{
			(registery.Register<Types>(), ...);
		}
	};
}
