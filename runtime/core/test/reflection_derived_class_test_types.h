// Copyright (c) 2023-2026 noxitro
// SPDX-License-Identifier: MIT

/// @file	reflection_derived_class_test_types.h
/// @brief	nox::reflection::ForeachDerivedClassInfoList を検証するためのテスト用型。
/// @details リフレクション生成器に見せるために、core/test/test_types.h からだけインクルードする。
///
///          継承の形は次のとおり。Outside の 2 つは、Root の派生クラスではないことを確かめるために置く。
///
///          nox::Object
///          ├ Root
///          │ ├ ChildA
///          │ │ └ GrandchildA
///          │ ├ ChildB
///          │ │ ├ GrandchildB1
///          │ │ │ └ GreatGrandchildB1
///          │ │ └ GrandchildB2
///          │ └ ChildC
///          ├ Outside
///          │ └ OutsideChild
///          └ UnregisteredBase<int> (テンプレートの実体なので、リフレクション情報が無い)
///            └ UnregisteredBaseChild
#pragma once

namespace nox::test::derived_class
{
	class Root : public nox::Object
	{
		NOX_DECLARE_OBJECT(Root, nox::Object);
	};

	class ChildA : public nox::test::derived_class::Root
	{
		NOX_DECLARE_OBJECT(ChildA, nox::test::derived_class::Root);
	};

	class ChildB : public nox::test::derived_class::Root
	{
		NOX_DECLARE_OBJECT(ChildB, nox::test::derived_class::Root);
	};

	class ChildC final : public nox::test::derived_class::Root
	{
		NOX_DECLARE_OBJECT(ChildC, nox::test::derived_class::Root);
	};

	class GrandchildA final : public nox::test::derived_class::ChildA
	{
		NOX_DECLARE_OBJECT(GrandchildA, nox::test::derived_class::ChildA);
	};

	class GrandchildB1 : public nox::test::derived_class::ChildB
	{
		NOX_DECLARE_OBJECT(GrandchildB1, nox::test::derived_class::ChildB);
	};

	class GrandchildB2 final : public nox::test::derived_class::ChildB
	{
		NOX_DECLARE_OBJECT(GrandchildB2, nox::test::derived_class::ChildB);
	};

	class GreatGrandchildB1 final : public nox::test::derived_class::GrandchildB1
	{
		NOX_DECLARE_OBJECT(GreatGrandchildB1, nox::test::derived_class::GrandchildB1);
	};

	class Outside : public nox::Object
	{
		NOX_DECLARE_OBJECT(Outside, nox::Object);
	};

	class OutsideChild final : public nox::test::derived_class::Outside
	{
		NOX_DECLARE_OBJECT(OutsideChild, nox::test::derived_class::Outside);
	};

	template<class T>
	class UnregisteredBase : public nox::Object
	{
		NOX_DECLARE_OBJECT(UnregisteredBase, nox::Object);
	};

	class UnregisteredBaseChild final : public nox::test::derived_class::UnregisteredBase<int>
	{
		NOX_DECLARE_OBJECT(UnregisteredBaseChild, nox::test::derived_class::UnregisteredBase<int>);
	};
}
