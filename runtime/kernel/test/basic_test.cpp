//	Copyright (c) 2023-2026 noxitro
//	SPDX-License-Identifier: MIT

///	@file	basic_test.cpp
///	@brief	kernel の基本機能テスト

#include "pch.h"
#include "../basic_type.h"
#include "../reflection_type.h"
#include "../reflection_type_definition.h"
#include "../reflection_type_utility.h"
#include "../type_traits/function_signature.h"
#include "../type_traits/type_name.h"
#include "../os.h"

namespace
{
	struct ReflectionTypeUtilityTestType
	{
		int value{};
		static inline int static_value = 0;

		void MemberFunction() noexcept {}
		static void StaticFunction() noexcept {}
	};

	void FreeFunction() noexcept {}
	int g_free_value = 0;
}

//	型名の正規化を確かめるための型。綴りを期待値に固定したいので、
//	ツールセットで綴りが割れる無名名前空間には置かない。
struct TypeNameProbe
{
	int value{};
};

namespace type_name_probe
{
	struct Nested
	{
		struct Value
		{
			int value{};
		};

		enum class Kind : nox::uint8
		{
			A,
		};
	};

	template<class T>
	struct Box
	{
		T value{};
	};

	template<class T, class U>
	struct Pair
	{
		T first{};
		U second{};
	};
}

// 基本型のテスト
TEST(KernelBasicTest, BasicTypes)
{
	// サイズの検証
	EXPECT_EQ(sizeof(nox::int8), 1);
	EXPECT_EQ(sizeof(nox::int16), 2);
	EXPECT_EQ(sizeof(nox::int32), 4);
	EXPECT_EQ(sizeof(nox::int64), 8);
	
	EXPECT_EQ(sizeof(nox::uint8), 1);
	EXPECT_EQ(sizeof(nox::uint16), 2);
	EXPECT_EQ(sizeof(nox::uint32), 4);
	EXPECT_EQ(sizeof(nox::uint64), 8);
	
	EXPECT_EQ(sizeof(nox::float_t), 4);
	EXPECT_EQ(sizeof(nox::double_t), 8);
}

// ポインタ型のテスト
TEST(KernelBasicTest, PointerTypes)
{
	// intptr と uintptr のサイズはプラットフォーム依存
	// x64 では 8 バイトのはず
	EXPECT_EQ(sizeof(nox::intptr), sizeof(void*));
	EXPECT_EQ(sizeof(nox::uintptr), sizeof(void*));
}

TEST(KernelBasicTest, MemberFunctionsAreNotMarkedStatic)
{
	using MemberFunction = nox::to_member_function_pointer_t<void() noexcept, ReflectionTypeUtilityTestType>;
	using StaticFunction = decltype(&ReflectionTypeUtilityTestType::StaticFunction);
	using FreeFunctionType = decltype(&FreeFunction);

	EXPECT_FALSE(nox::util::IsBitAnd(
		nox::reflection::GetFunctionAttributeFlags<MemberFunction>(),
		nox::reflection::FunctionAttributeFlag::Static));
	EXPECT_TRUE(nox::util::IsBitAnd(
		nox::reflection::GetFunctionAttributeFlags<StaticFunction>(),
		nox::reflection::FunctionAttributeFlag::Static));
	EXPECT_TRUE(nox::util::IsBitAnd(
		nox::reflection::GetFunctionAttributeFlags<FreeFunctionType>(),
		nox::reflection::FunctionAttributeFlag::Static));
}

TEST(KernelBasicTest, MemberFieldsAreNotMarkedStatic)
{
	using MemberField = decltype(&ReflectionTypeUtilityTestType::value);
	using StaticField = decltype(&ReflectionTypeUtilityTestType::static_value);
	using FreeField = decltype(&g_free_value);

	EXPECT_FALSE(nox::util::IsBitAnd(
		nox::reflection::GetFieldAttributeFlags<MemberField>(),
		nox::reflection::VariableAttributeFlag::Static));
	EXPECT_TRUE(nox::util::IsBitAnd(
		nox::reflection::GetFieldAttributeFlags<StaticField>(),
		nox::reflection::VariableAttributeFlag::Static));
	EXPECT_TRUE(nox::util::IsBitAnd(
		nox::reflection::GetFieldAttributeFlags<FreeField>(),
		nox::reflection::VariableAttributeFlag::Static));
}

//	nox::util::GetTypeName は MSVC / clang-cl で同じ綴りになるよう正規化してある。
//	期待値をリテラルで書けること自体が、ツールセット間で一致している証拠になる
//	(修正前は MSVC が "struct TypeNameProbe"、clang-cl が " TypeNameProbe" を返していた)。
TEST(KernelBasicTest, TypeNameIsNormalizedAcrossToolsets)
{
	EXPECT_EQ(nox::util::GetTypeName<TypeNameProbe>(), "TypeNameProbe");
	EXPECT_EQ(nox::util::GetTypeName<type_name_probe::Nested::Value>(), "type_name_probe::Nested::Value");
	EXPECT_EQ(nox::util::GetTypeName<type_name_probe::Nested::Kind>(), "type_name_probe::Nested::Kind");
	EXPECT_EQ(nox::util::GetTypeName<type_name_probe::Box<TypeNameProbe>>(), "type_name_probe::Box<TypeNameProbe>");
	EXPECT_EQ(
		(nox::util::GetTypeName<type_name_probe::Pair<nox::int32, type_name_probe::Nested::Kind>>()),
		"type_name_probe::Pair<int,type_name_probe::Nested::Kind>");
	EXPECT_EQ(nox::util::GetTypeName<TypeNameProbe*>(), "TypeNameProbe*");
	EXPECT_EQ(nox::util::GetTypeName<const TypeNameProbe&>(), "const TypeNameProbe&");
	EXPECT_EQ(nox::util::GetTypeName<const TypeNameProbe* const*>(), "const TypeNameProbe*const*");
	EXPECT_EQ(nox::util::GetTypeName<nox::int64>(), "long long");
	EXPECT_EQ(nox::util::GetTypeName<nox::uint64>(), "unsigned long long");
	EXPECT_EQ(nox::util::GetTypeName<void>(), "void");
}

namespace
{
	//	上位の cv 修飾・参照だけが違う型の名前は、元の型の名前に綴りを足して作っている
	//	(コンパイル時間を削るため)。正規化し直した場合と同じ文字列になることを確かめる。
	//	一致しないと型IDも変わってしまう。違っていれば両方の綴りが失敗のメッセージに出る。
	template<class T>
	void ExpectComposedTypeName()
	{
		static_assert(nox::util::detail::is_composable_type_name_v<T>);
		EXPECT_EQ(nox::util::GetTypeName<T>(), nox::util::detail::NormalizedTypeName<T>::View());
	}

	template<class U>
	void ExpectComposedTypeNames()
	{
		ExpectComposedTypeName<const U>();
		ExpectComposedTypeName<volatile U>();
		ExpectComposedTypeName<const volatile U>();
		if constexpr (!std::is_void_v<U>)
		{
			ExpectComposedTypeName<U&>();
			ExpectComposedTypeName<const U&>();
			ExpectComposedTypeName<volatile U&>();
			ExpectComposedTypeName<const volatile U&>();
			ExpectComposedTypeName<U&&>();
			ExpectComposedTypeName<const U&&>();
			ExpectComposedTypeName<volatile U&&>();
			ExpectComposedTypeName<const volatile U&&>();
		}
	}
}

TEST(KernelBasicTest, QualifiedTypeNameMatchesNormalizedName)
{
	ExpectComposedTypeNames<TypeNameProbe>();
	ExpectComposedTypeNames<type_name_probe::Nested::Value>();
	ExpectComposedTypeNames<type_name_probe::Nested::Kind>();
	ExpectComposedTypeNames<type_name_probe::Box<TypeNameProbe>>();
	ExpectComposedTypeNames<type_name_probe::Pair<nox::int32, type_name_probe::Nested::Kind>>();
	ExpectComposedTypeNames<nox::int64>();
	ExpectComposedTypeNames<nox::uint64>();
	ExpectComposedTypeNames<float>();
	ExpectComposedTypeNames<bool>();
	ExpectComposedTypeNames<char16_t>();
	ExpectComposedTypeNames<std::nullptr_t>();
	ExpectComposedTypeNames<void>();

	//	ポインタ・配列は修飾の位置が変わるので組み立ての対象外 (正規化に任せる)
	static_assert(!nox::util::detail::is_composable_type_name_v<TypeNameProbe* const>);
	static_assert(!nox::util::detail::is_composable_type_name_v<const TypeNameProbe*&>);
	static_assert(!nox::util::detail::is_composable_type_name_v<const int(&)[3]>);
	static_assert(!nox::util::detail::is_composable_type_name_v<TypeNameProbe>);
}

namespace type_convertible_probe
{
	struct Copyable
	{
		int value;
	};

	struct NotCopyable
	{
		NotCopyable() = default;
		NotCopyable(const NotCopyable&) = delete;
		NotCopyable& operator=(const NotCopyable&) = delete;
	};

	struct MoveOnly
	{
		MoveOnly() = default;
		MoveOnly(MoveOnly&&) = default;
		MoveOnly& operator=(MoveOnly&&) = default;
	};

	struct Abstract
	{
		virtual void Execute() = 0;
	};

	struct Derived final : Copyable {};

	enum class Mode : nox::uint8 { A };

	/// @brief const / volatile / 参照の付け方の全通り
	template<class T>
	using ModifierList = std::tuple<
		T, std::add_const_t<T>, std::add_volatile_t<T>, std::add_cv_t<T>,
		std::add_lvalue_reference_t<T>, std::add_lvalue_reference_t<std::add_const_t<T>>, std::add_lvalue_reference_t<std::add_volatile_t<T>>, std::add_lvalue_reference_t<std::add_cv_t<T>>,
		std::add_rvalue_reference_t<T>, std::add_rvalue_reference_t<std::add_const_t<T>>, std::add_rvalue_reference_t<std::add_volatile_t<T>>, std::add_rvalue_reference_t<std::add_cv_t<T>>>;

	template<class From, class To>
	void ExpectSameAsStandard()
	{
		//	コピーできない型は、標準では自分自身へも変換できない。型情報では、同じ型なら常に変換可能とする
		constexpr bool expected = std::is_same_v<From, To> || std::is_convertible_v<From, To>;
		const nox::reflection::Type& from = nox::reflection::Typeof<From>();
		const nox::reflection::Type& to = nox::reflection::Typeof<To>();
		EXPECT_EQ(from.IsConvertible(to), expected) << from.GetTypeName() << " -> " << to.GetTypeName();
	}

	template<class T>
	void ExpectAllModifiersSameAsStandard()
	{
		[]<class... From>(std::type_identity<std::tuple<From...>>)
		{
			([]<class F, class... To>(std::type_identity<F>, std::type_identity<std::tuple<To...>>)
				{
					(ExpectSameAsStandard<F, To>(), ...);
				}(std::type_identity<From>{}, std::type_identity<ModifierList<T>>{}), ...);
		}(std::type_identity<ModifierList<T>>{});
	}
}

/// @brief const / volatile / 参照だけが違う型どうしの変換は、全ての組で std::is_convertible と同じ答えになる
TEST(KernelBasicTest, TypeIsConvertibleMatchesStandardForAllModifiers)
{
	type_convertible_probe::ExpectAllModifiersSameAsStandard<int>();
	type_convertible_probe::ExpectAllModifiersSameAsStandard<int*>();
	type_convertible_probe::ExpectAllModifiersSameAsStandard<const int*>();
	type_convertible_probe::ExpectAllModifiersSameAsStandard<void>();
	type_convertible_probe::ExpectAllModifiersSameAsStandard<void(int)>();
	type_convertible_probe::ExpectAllModifiersSameAsStandard<type_convertible_probe::Mode>();
	type_convertible_probe::ExpectAllModifiersSameAsStandard<type_convertible_probe::Copyable>();
	type_convertible_probe::ExpectAllModifiersSameAsStandard<type_convertible_probe::NotCopyable>();
	type_convertible_probe::ExpectAllModifiersSameAsStandard<type_convertible_probe::MoveOnly>();
	type_convertible_probe::ExpectAllModifiersSameAsStandard<type_convertible_probe::Abstract>();
}

/// @brief 修飾を外した型が違えば、標準では変換できる組でも変換不可とする
TEST(KernelBasicTest, TypeIsConvertibleRejectsDifferentTypes)
{
	EXPECT_FALSE(nox::reflection::Typeof<int>().IsConvertible<float>());
	EXPECT_FALSE(nox::reflection::Typeof<int>().IsConvertible<int*>());
	EXPECT_FALSE(nox::reflection::Typeof<int*>().IsConvertible<const int*>());
	EXPECT_FALSE((nox::reflection::Typeof<type_convertible_probe::Derived&>().IsConvertible<type_convertible_probe::Copyable&>()));
	EXPECT_FALSE(nox::reflection::GetInvalidType().IsConvertible(nox::reflection::GetInvalidType()));
}

//	型IDは正規化済みの型名のCRC32。ツールセットによらず同じ値になる。
TEST(KernelBasicTest, UniqueTypeIdIsCrc32OfTypeName)
{
	EXPECT_EQ(nox::util::GetUniqueTypeID<TypeNameProbe>(), nox::util::Crc32(nox::util::GetTypeName<TypeNameProbe>()));
	EXPECT_EQ(nox::util::GetUniqueTypeID<nox::int64>(), nox::util::Crc32(nox::util::GetTypeName<nox::int64>()));
	EXPECT_NE(nox::util::GetUniqueTypeID<TypeNameProbe>(), nox::util::GetUniqueTypeID<type_name_probe::Nested::Value>());
}

namespace
{
	//	テストから直接叩ける形 (引数列を受け取る版) を検証する。
	//	プロセスの実引数には触らないので、実行環境に依存しない。
	constexpr const nox::char16* k_command_line_args[] = {
		u"runtime.exe",
		u"--solution-dir=E:/work/Nox/runtime/",
		u"--colon-style:value",
		u"--flag",
		u"--empty=",
		u"--contains=a=b",
		u"--solution-dir-extra=ignored",
	};

	constexpr std::span<const nox::char16* const> CommandLineArgs()noexcept
	{
		return std::span<const nox::char16* const>(k_command_line_args);
	}
}

//	区切り文字は値に含めない。--solution-dir=X で "=X" が返っていたのが元の不具合。
TEST(KernelBasicTest, CommandLineArgValueDropsSeparator)
{
	const auto value = nox::os::TryGetCommandLineArgValue(CommandLineArgs(), u"--solution-dir");
	ASSERT_TRUE(value.has_value());
	EXPECT_EQ(*value, std::u16string_view(u"E:/work/Nox/runtime/"));

	const auto colon = nox::os::TryGetCommandLineArgValue(CommandLineArgs(), u"--colon-style");
	ASSERT_TRUE(colon.has_value());
	EXPECT_EQ(*colon, std::u16string_view(u"value"));
}

//	値の中に区切り文字があっても、落とすのは先頭の1つだけ。
TEST(KernelBasicTest, CommandLineArgValueKeepsSeparatorsInsideValue)
{
	const auto value = nox::os::TryGetCommandLineArgValue(CommandLineArgs(), u"--contains");
	ASSERT_TRUE(value.has_value());
	EXPECT_EQ(*value, std::u16string_view(u"a=b"));
}

//	キーは在るが値が無い場合は、見つからなかった (nullopt) と区別する。
TEST(KernelBasicTest, CommandLineArgValueDistinguishesEmptyFromMissing)
{
	const auto flag = nox::os::TryGetCommandLineArgValue(CommandLineArgs(), u"--flag");
	ASSERT_TRUE(flag.has_value());
	EXPECT_TRUE(flag->empty());

	const auto empty = nox::os::TryGetCommandLineArgValue(CommandLineArgs(), u"--empty");
	ASSERT_TRUE(empty.has_value());
	EXPECT_TRUE(empty->empty());

	EXPECT_FALSE(nox::os::TryGetCommandLineArgValue(CommandLineArgs(), u"--missing").has_value());
}

//	「キーで始まる」だけの判定だと --solution-dir が --solution-dir-extra を拾ってしまう。
TEST(KernelBasicTest, CommandLineArgValueDoesNotMatchLongerKey)
{
	EXPECT_FALSE(nox::os::TryGetCommandLineArgValue(CommandLineArgs(), u"--solution").has_value());
	EXPECT_FALSE(nox::os::TryGetCommandLineArgValue(CommandLineArgs(), u"--fla").has_value());

	//	先に現れた --solution-dir= を拾い、--solution-dir-extra= を拾わない
	const auto value = nox::os::TryGetCommandLineArgValue(CommandLineArgs(), u"--solution-dir");
	ASSERT_TRUE(value.has_value());
	EXPECT_NE(*value, std::u16string_view(u"ignored"));
}

//	nullptr が混ざっていても落ちない。
TEST(KernelBasicTest, CommandLineArgValueSkipsNullArgument)
{
	const nox::char16* args[] = { nullptr, u"--key=value", nullptr };
	const auto value = nox::os::TryGetCommandLineArgValue(
		std::span<const nox::char16* const>(args), u"--key");
	ASSERT_TRUE(value.has_value());
	EXPECT_EQ(*value, std::u16string_view(u"value"));
}

//	キーの有無判定も同じ規則に従う。
TEST(KernelBasicTest, ContainsCommandLineArgKeyFollowsTheSameRule)
{
	EXPECT_TRUE(nox::os::ContainsCommandLineArgKey(CommandLineArgs(), u"--flag"));
	EXPECT_TRUE(nox::os::ContainsCommandLineArgKey(CommandLineArgs(), u"--solution-dir"));
	EXPECT_TRUE(nox::os::ContainsCommandLineArgKey(CommandLineArgs(), u"--colon-style"));
	EXPECT_FALSE(nox::os::ContainsCommandLineArgKey(CommandLineArgs(), u"--solution"));
	EXPECT_FALSE(nox::os::ContainsCommandLineArgKey(CommandLineArgs(), u"--missing"));
}
