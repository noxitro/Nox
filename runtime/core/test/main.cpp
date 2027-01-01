//	Copyright (c) 2023-2026 noxitro
//	SPDX-License-Identifier: MIT

///	@file	main.cpp
///	@brief	core_test のエントリポイント
///	@details	core のテストは kernel_test と違い、
///				nox::memory と nox::reflection の初期化を前提にする
///				(リフレクションのデータベースは nox::reflection::Initialize() で
///				生成コードの登録関数を呼んで初めて引ける)。
///				順序は runtime の nox::EntryPoint と揃えてある。

#include	"pch.h"

int main(int argc, char** argv)
{
	::testing::InitGoogleTest(&argc, argv);

	nox::memory::Initialize(std::numeric_limits<nox::int32>::max(), true);
	nox::reflection::Initialize();
	nox::World::GlobalInitialize();

	const int result = RUN_ALL_TESTS();

	nox::World::GlobalTerminate();
	nox::reflection::Finalize();
	nox::memory::ReleaseBootMemory();
	nox::memory::Finialize();

	return result;
}
