//	Copyright (c) 2023-2026 noxitro
//	SPDX-License-Identifier: MIT

///	@file	reflection_derived_class_test.cpp
///	@brief	nox::reflection::ForeachDerivedClassInfoList が、派生クラスを漏れも重複もなく列挙することの検証。
///	@details	対象の型と継承の形は core/test/reflection_derived_class_test_types.h にある。
///				登録の順番は決まっていないので、並びは比べずに、型名を整列した一覧で比べる。
#include	"pch.h"

#include	"reflection_derived_class_test_types.h"

namespace
{
	using namespace nox::test::derived_class;

	std::string_view GetName(const nox::reflection::ClassInfo& class_info)
	{
		const std::u8string_view name = class_info.GetFullName();
		return std::string_view(reinterpret_cast<const char*>(name.data()), name.size());
	}

	///	@brief	登録が漏れていたら、落とさずに、比べた結果で分かるようにする
	template<class T>
	std::string_view NameOf()
	{
		const nox::reflection::ClassInfo* const class_info = nox::reflection::FindClassInfo<T>();
		return class_info != nullptr ? GetName(*class_info) : std::string_view("(リフレクション情報が無い)");
	}

	template<class... Types>
	std::vector<std::string_view> NamesOf()
	{
		std::vector<std::string_view> names{ NameOf<Types>()... };
		std::ranges::sort(names);
		return names;
	}

	template<class T>
	std::vector<std::string_view> CollectInOrder(const bool include_self, const bool recursive)
	{
		std::vector<std::string_view> names;
		nox::reflection::ForeachDerivedClassInfoList<T>(
			[&names](const nox::reflection::ClassInfo& class_info) { names.emplace_back(GetName(class_info)); },
			include_self,
			recursive);
		return names;
	}

	template<class T>
	std::vector<std::string_view> Collect(const bool include_self, const bool recursive)
	{
		std::vector<std::string_view> names = CollectInOrder<T>(include_self, recursive);
		std::ranges::sort(names);
		return names;
	}
}

///	@brief	直下に派生クラスが複数あっても、孫より下があっても、全部を 1 度ずつ渡す。
TEST(ReflectionDerivedClass, RecursiveListsAllDescendants)
{
	EXPECT_EQ(
		Collect<Root>(false, true),
		(NamesOf<ChildA, ChildB, ChildC, GrandchildA, GrandchildB1, GrandchildB2, GreatGrandchildB1>()));
}

///	@brief	recursive が false なら、直下の派生クラスだけを全部渡す。
TEST(ReflectionDerivedClass, NonRecursiveListsDirectChildrenOnly)
{
	EXPECT_EQ(Collect<Root>(false, false), (NamesOf<ChildA, ChildB, ChildC>()));
	EXPECT_EQ(Collect<ChildB>(false, false), (NamesOf<GrandchildB1, GrandchildB2>()));
}

///	@brief	include_self が true なら、自分を最初に 1 度だけ渡す。
TEST(ReflectionDerivedClass, IncludeSelfComesFirst)
{
	const std::vector<std::string_view> recursive = CollectInOrder<ChildB>(true, true);
	ASSERT_EQ(recursive.size(), 4u);
	EXPECT_EQ(recursive.front(), NameOf<ChildB>());
	EXPECT_EQ(Collect<ChildB>(true, true), (NamesOf<ChildB, GrandchildB1, GrandchildB2, GreatGrandchildB1>()));

	const std::vector<std::string_view> direct = CollectInOrder<ChildB>(true, false);
	ASSERT_EQ(direct.size(), 3u);
	EXPECT_EQ(direct.front(), NameOf<ChildB>());
}

///	@brief	途中の型から始めても、その兄弟や、別の枝の型を渡さない。
TEST(ReflectionDerivedClass, DoesNotLeakIntoSiblings)
{
	EXPECT_EQ(Collect<ChildA>(false, true), (NamesOf<GrandchildA>()));
	EXPECT_EQ(Collect<Outside>(false, true), (NamesOf<OutsideChild>()));
}

///	@brief	派生クラスが無い型では、自分を含めるときだけ 1 度呼ぶ。
TEST(ReflectionDerivedClass, LeafHasNoDescendants)
{
	EXPECT_TRUE(Collect<ChildC>(false, true).empty());
	EXPECT_TRUE(Collect<ChildC>(false, false).empty());
	EXPECT_EQ(Collect<ChildC>(true, true), (NamesOf<ChildC>()));
}

///	@brief	リフレクション情報の無い型を渡しても、自分は渡さずに、派生クラスだけを渡す。
TEST(ReflectionDerivedClass, TargetWithoutClassInfoIsNotPassed)
{
	using Target = UnregisteredBase<int>;
	ASSERT_EQ(nox::reflection::FindClassInfo<Target>(), nullptr) << "情報の無い型である前提が崩れている";

	EXPECT_EQ(Collect<Target>(true, true), (NamesOf<UnregisteredBaseChild>()));
	EXPECT_EQ(Collect<Target>(false, false), (NamesOf<UnregisteredBaseChild>()));
}
