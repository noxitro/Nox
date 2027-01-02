//	Copyright (c) 2023-2026 noxitro
//	SPDX-License-Identifier: MIT

///	@file	reflection_function_test.cpp
///	@brief	nox::reflection::FunctionInfo の呼び出しと、ClassInfo::GetConstructor の回帰テスト。
///	@details	検証対象は引数のチェックなので、型情報は生成コードと同じ形でここに手で組む。
///				コンストラクタは生成器がまだ書き出さないので、手で組まないと試せない。

#include	"pch.h"

namespace
{
	struct Calculator
	{
		nox::int32 base = 0;

		inline nox::int32 Add(const nox::int32 value)const noexcept { return base + value; }
		inline void Reset()noexcept { base = 0; }
		static inline nox::int32 Double(const nox::int32 value)noexcept { return value * 2; }
	};

	using AddFunction = decltype(&Calculator::Add);
	using ResetFunction = decltype(&Calculator::Reset);
	using DoubleFunction = decltype(&Calculator::Double);

	constexpr nox::reflection::FunctionArgumentInfo kValueParam(u8"value", nullptr, 0u, nox::reflection::Typeof<nox::int32>());
	constexpr std::reference_wrapper<const nox::reflection::FunctionArgumentInfo> kValueParamList[] = { kValueParam };

	constexpr std::array kAddHolderTable = {
		std::tuple{ +[](void** args)->nox::int32 { return static_cast<Calculator*>(args[0])->Add(*static_cast<nox::int32*>(args[1])); }, std::uint8_t{ 1u } }
	};
	constexpr std::array kResetHolderTable = {
		std::tuple{ +[](void** args)->void { static_cast<Calculator*>(args[0])->Reset(); }, std::uint8_t{ 0u } }
	};
	constexpr std::array kDoubleHolderTable = {
		std::tuple{ +[](void** args)->nox::int32 { return Calculator::Double(*static_cast<nox::int32*>(args[0])); }, std::uint8_t{ 1u } }
	};

	constexpr auto kAddInfo = nox::reflection::detail::CreateFunctionInfo<AddFunction>(
		nox::GetFunctionPointerId<&Calculator::Add>(), u8"Add", u8"Calculator::Add", u8"",
		nox::reflection::AccessLevel::Public, nullptr, 0u, kValueParamList, 1u,
		nox::reflection::FunctionAttributeFlag::None, kAddHolderTable.data(), 1u);

	constexpr auto kResetInfo = nox::reflection::detail::CreateFunctionInfo<ResetFunction>(
		nox::GetFunctionPointerId<&Calculator::Reset>(), u8"Reset", u8"Calculator::Reset", u8"",
		nox::reflection::AccessLevel::Public, nullptr, 0u, nullptr, 0u,
		nox::reflection::FunctionAttributeFlag::None, kResetHolderTable.data(), 1u);

	constexpr auto kDoubleInfo = nox::reflection::detail::CreateFunctionInfo<DoubleFunction>(
		nox::GetFunctionPointerId<&Calculator::Double>(), u8"Double", u8"Calculator::Double", u8"",
		nox::reflection::AccessLevel::Public, nullptr, 0u, kValueParamList, 1u,
		nox::reflection::FunctionAttributeFlag::None, kDoubleHolderTable.data(), 1u);

	constexpr nox::reflection::FunctionArgumentInfo kMoveParam(u8"other", nullptr, 0u, nox::reflection::Typeof<Calculator&&>());
	constexpr nox::reflection::FunctionArgumentInfo kCopyParam(u8"other", nullptr, 0u, nox::reflection::Typeof<const Calculator&>());
	constexpr std::reference_wrapper<const nox::reflection::FunctionArgumentInfo> kMoveParamList[] = { kMoveParam };
	constexpr std::reference_wrapper<const nox::reflection::FunctionArgumentInfo> kCopyParamList[] = { kCopyParam };

	/// @brief コンストラクタの関数情報を作る。コンストラクタにはポインタが無いので、IDは別の関数のものを借りる
	[[nodiscard]] constexpr nox::reflection::FunctionInfo CreateConstructorInfo(
		const std::reference_wrapper<const nox::reflection::FunctionArgumentInfo>* const param_list,
		const std::uint8_t param_list_length,
		const nox::reflection::FunctionAttributeFlag attribute_flag)noexcept
	{
		return nox::reflection::FunctionInfo(
			u8"Calculator", u8"Calculator::Calculator", u8"", nullptr, 0u,
			nox::GetFunctionPointerId<&Calculator::Reset>(), param_list, param_list_length,
			nox::reflection::Typeof<Calculator>(), nox::reflection::GetInvalidType(),
			nox::reflection::AccessLevel::Public, attribute_flag);
	}

	constexpr nox::reflection::FunctionInfo kDefaultConstructor = CreateConstructorInfo(nullptr, 0u, nox::reflection::FunctionAttributeFlag::DefaultConstructor);
	constexpr nox::reflection::FunctionInfo kMoveConstructor = CreateConstructorInfo(kMoveParamList, 1u, nox::reflection::FunctionAttributeFlag::MoveConstructor);
	constexpr nox::reflection::FunctionInfo kCopyConstructor = CreateConstructorInfo(kCopyParamList, 1u, nox::reflection::FunctionAttributeFlag::CopyConstructor);

	//	型の合わないものを飛ばして次を調べることを確かめるので、ムーブをコピーより先に置く
	constexpr std::reference_wrapper<const nox::reflection::FunctionInfo> kFunctionList[] = { kDefaultConstructor, kMoveConstructor, kCopyConstructor };

	constexpr nox::reflection::ClassInfo kCalculatorInfo(
		nox::reflection::Typeof<Calculator>(), u8"Calculator", u8"Calculator", u8"",
		nox::reflection::GetInvalidType(), nullptr, 0u, nullptr, 0u, nullptr, 0u,
		kFunctionList, 3u, nullptr, 0u, nullptr, 0u);

	/// @brief 引数の型を 1 つ渡してコンストラクタを探す
	template<class T>
	[[nodiscard]] const nox::reflection::FunctionInfo* FindConstructorWith()noexcept
	{
		const std::array<std::reference_wrapper<const nox::reflection::Type>, 1> type_list = { nox::reflection::Typeof<T>() };
		return kCalculatorInfo.GetConstructor(std::span<const std::reference_wrapper<const nox::reflection::Type>>(type_list));
	}
}

//	=========================================================================
//	FunctionInfo::TryInvoke
//	=========================================================================

///	@brief	メンバ関数を、インスタンスと引数を渡して呼べること。
///	@note	引数の型を調べるループが、渡した引数の数を 1 つ超えて読んでいたバグの回帰ゲート。
TEST(ReflectionFunctionTest, MemberFunctionIsInvoked)
{
	Calculator calculator{ .base = 10 };

	const nox::reflection::ReflectionOptional<nox::int32> result = kAddInfo.TryInvoke<nox::int32>(calculator, nox::int32{ 5 });
	ASSERT_TRUE(result.has_value());
	EXPECT_EQ(*result, 15);
}

///	@brief	引数の無いメンバ関数を、インスタンスだけを渡して呼べること。
TEST(ReflectionFunctionTest, MemberFunctionWithoutParameterIsInvoked)
{
	Calculator calculator{ .base = 10 };

	EXPECT_TRUE(kResetInfo.TryInvoke(calculator).has_value());
	EXPECT_EQ(calculator.base, 0);
}

///	@brief	静的メンバ関数を、引数だけを渡して呼べること。
TEST(ReflectionFunctionTest, StaticFunctionIsInvoked)
{
	const nox::reflection::ReflectionOptional<nox::int32> result = kDoubleInfo.TryInvoke<nox::int32>(nox::int32{ 21 });
	ASSERT_TRUE(result.has_value());
	EXPECT_EQ(*result, 42);
}

///	@brief	引数の型や数が合わないときは、呼ばずに nullopt を返すこと。
TEST(ReflectionFunctionTest, MismatchedArgumentsAreRejected)
{
	Calculator calculator{ .base = 10 };

	//	引数の型が違う
	EXPECT_FALSE(kAddInfo.TryInvoke<nox::int32>(calculator, 1.0f).has_value());
	EXPECT_FALSE(kDoubleInfo.TryInvoke<nox::int32>(1.0f).has_value());

	//	インスタンスの型が違う
	EXPECT_FALSE(kAddInfo.TryInvoke<nox::int32>(nox::int32{ 1 }, nox::int32{ 1 }).has_value());

	//	引数が足りない・多い
	EXPECT_FALSE(kAddInfo.TryInvoke<nox::int32>(calculator).has_value());
	EXPECT_FALSE(kAddInfo.TryInvoke<nox::int32>(calculator, nox::int32{ 1 }, nox::int32{ 2 }).has_value());
}

///	@brief	メンバ関数をインスタンス無しで呼ぼうとしたら、nullopt を返すこと。
TEST(ReflectionFunctionTest, MemberFunctionWithoutInstanceIsRejected)
{
	EXPECT_FALSE(kAddInfo.TryInvoke<nox::int32>().has_value());
	EXPECT_FALSE(kResetInfo.TryInvoke().has_value());
}

//	=========================================================================
//	ClassInfo::GetConstructor
//	=========================================================================

///	@brief	引数の型が合うコンストラクタを返すこと。
TEST(ReflectionFunctionTest, GetConstructorReturnsMatchingConstructor)
{
	EXPECT_EQ(kCalculatorInfo.GetConstructor(std::span<const std::reference_wrapper<const nox::reflection::Type>>{}), &kDefaultConstructor);
	EXPECT_EQ(FindConstructorWith<Calculator&&>(), &kMoveConstructor);

	//	const 左辺値からはムーブできないので、先にあるムーブコンストラクタを飛ばす
	EXPECT_EQ(FindConstructorWith<const Calculator&>(), &kCopyConstructor);
}

///	@brief	引数の型が合うコンストラクタが無ければ nullptr を返すこと。
///	@note	型が合わなくても、引数の数が合う最初のコンストラクタを返していたバグの回帰ゲート。
TEST(ReflectionFunctionTest, GetConstructorRejectsDifferentArgumentType)
{
	EXPECT_EQ(FindConstructorWith<nox::int32>(), nullptr);
	EXPECT_EQ(FindConstructorWith<const nox::int32&>(), nullptr);
}
