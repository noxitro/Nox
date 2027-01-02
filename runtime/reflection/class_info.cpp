// Copyright (c) 2023-2026 noxitro
// SPDX-License-Identifier: MIT

///	@file	user_defined_compound_type_info.cpp
///	@brief	user_defined_compound_type_info
#include	"pch.h"
#include	"class_info.h"

#include	"reflection_object.h"
#include	"function_info.h"
#include	"variable_info.h"
#include	"database.h"

const class nox::reflection::ReflectionObject* nox::reflection::ClassInfo::GetAttribute(const nox::reflection::Type& type)const noexcept
{
	if (attribute_list_ == nullptr || attribute_length_ == 0)
	{
		return nullptr;
	}
	for (std::uint8_t i = 0; i < attribute_length_; ++i)
	{
		const nox::reflection::ReflectionObject& attribute = attribute_list_[i];
		if (attribute.GetType() == type)
		{
			return &attribute;
		}
	}
	return nullptr;
}

const nox::reflection::ClassInfo& nox::reflection::ClassInfo::GetExternalClassTypeInfo()const noexcept
{
	 return nox::util::Deref(nox::reflection::FindClassInfo(external_class_type_)); 
}

bool	nox::reflection::ClassInfo::IsBaseOf(const nox::reflection::ClassInfo& derived)const noexcept
{
	return nox::reflection::IsBaseOf(*this, derived);
}

bool	nox::reflection::ClassInfo::IsBaseOf(const nox::reflection::Type& derived)const noexcept
{
	return nox::reflection::IsBaseOf(*this, derived);
}

bool	nox::reflection::ClassInfo::IsSubclassOf(const nox::reflection::Type& base)const noexcept
{
	for (const nox::reflection::Type& type : GetBaseTypeList())
	{
		if (type == base)
		{
			return true;
		}
	}
	return false;
}

const nox::reflection::FunctionInfo* nox::reflection::ClassInfo::GetConstructor(std::span<const std::reference_wrapper<const nox::reflection::Type>> typeList)const noexcept
{
	const nox::uint8 numType = static_cast<nox::uint8>(typeList.size());

	for (const nox::reflection::FunctionInfo& function_info : GetFunctionList())
	{
		if (function_info.IsConstructor() == false)
		{
			continue;
		}
		
		const auto paramTypeList = function_info.GetFunctionParamList();

		//	引数の数が超えている場合はスキップ
		
		if (paramTypeList.size() < numType)
		{
			continue;
		}

		//	非デフォルト引数の数よりも、少ない場合はスキップ
		nox::uint8 nonDefaultParamNum = function_info.GetNonDefaultParamLength();
		if (numType < nonDefaultParamNum)
		{
			continue;
		}
		
		//	型チェック
		bool is_convertible = true;
		for (nox::uint8 i = 0; i < numType; ++i)
		{
			const nox::reflection::FunctionArgumentInfo& argInfo = paramTypeList[i];
			const nox::reflection::Type& type = typeList[i];

			if (type.IsConvertible(argInfo.GetType()) == false)
			{
				is_convertible = false;
				break;
			}
		}

		//	変換できない引数があれば、次のコンストラクタを調べる
		if (is_convertible == false)
		{
			continue;
		}
		
		return &function_info;
	}

	return nullptr;
}

const nox::reflection::FunctionInfo* nox::reflection::ClassInfo::GetCopyConstructor()const noexcept
{
	for (const nox::reflection::FunctionInfo& function_info : GetFunctionList())
	{
		if (function_info.IsCopyConstructor() == true)
		{
			return &function_info;
		}
	}

	return nullptr;
}

const nox::reflection::FunctionInfo* nox::reflection::ClassInfo::GetMoveConstructor()const noexcept
{
	for (const nox::reflection::FunctionInfo& function_info : GetFunctionList())
	{
		if (function_info.IsMoveConstructor() == true)
		{
			return &function_info;
		}
	}
	
	return nullptr;
}