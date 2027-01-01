//	Copyright (c) 2023-2026 noxitro
//	SPDX-License-Identifier: MIT

///	@file	type.h
///	@brief	type
#pragma once
#include	<string_view>
#include	<span>
#include	<memory>
#include	<utility>
#include	"basic_type.h"
#include	"reflection_type_utility.h"
#include	"type_traits/function_signature.h"
#include	"type_id.h"

namespace nox::reflection
{
	//	前方宣言
	class IType;
	class Type;
	class EnumInfo;

	/// @brief 無効型IDを取得
	inline constexpr const nox::reflection::Type& GetInvalidType()noexcept;

	/// @brief nox::reflection::Typeの比較演算子
	/// @details	c++23以降でクラス内定義が可能になるため、c++20での定義
	[[nodiscard]]
	inline constexpr  bool operator==(const nox::reflection::Type& a, const nox::reflection::Type& b)noexcept { return &a == &b; }

	namespace detail
	{
		/// @brief		型情報構築情報
		/// @details	コンストラクタのパラメータが多すぎるため、構築情報を分離
		struct TypeDesc
		{
			TypeKind kind;
			TypeAttributeFlag attribute_flags;
			std::uint32_t size;
			std::uint32_t alignment;
			std::uint16_t array_rank;
			std::uint32_t array_extent;
			std::string_view name;
			void* (* const create_object)();
			void* (* const create_object_placement)(void*);
			void (* const destroy_at)(void*);
			
			/// @brief const / volatile / 参照だけが違う型への変換の可否。ビットの番号はGetModifierIndex()
			std::uint16_t convertible_mask;
		
			std::uint8_t argument_length;
			std::span<const std::reference_wrapper<const nox::reflection::Type>>(* const get_argument_type_list)(const Type& self)noexcept;
			const Type& remove_pointer_type;
			const Type& result_type;
			const Type& remove_element_type;
			const Type& remove_all_element_type;
			const Type& underlying_type;
			const Type& remove_const_type;
			const Type& remove_volatile_type;
			const Type& remove_reference_type;
			const Type& remove_all_modifiers_type;
			const Type& owner_type;
		};

		/// @brief ポインタ、参照が指す型を取得
		template<class T>
		inline constexpr const Type& GetRemovePointerType()noexcept;
		/// @brief 関数の戻り値の型を取得
		template<class T>
		inline constexpr const Type& GetResultType()noexcept;
		/// @brief 配列型から次元を除去した型を取得
		template<class T>
		inline constexpr const Type& GetRemoveExtentType()noexcept;
		/// @brief 配列型から全ての次元を除去した型を取得
		template<class T>
		inline constexpr const Type& GetRemoveAllExtentType()noexcept;
		/// @brief 基底型を取得
		template<class T>
		inline constexpr const Type& GetUnderlyingType()noexcept;
		/// @brief const を取り除いた型を取得
		template<class T>
		inline constexpr const Type& GetRemoveConstType()noexcept;
		/// @brief volatile を取り除いた型を取得
		template<class T>
		inline constexpr const Type& GetRemoveVolatileType()noexcept;
		/// @brief 参照を取り除いた型を取得
		template<class T>
		inline constexpr const Type& GetRemoveReferenceType()noexcept;
		/// @brief 全ての修飾子を取り除いた型を取得
		template<class T>
		inline constexpr const Type& GetRemoveAllModifiersType()noexcept;

		template<nox::concepts::FunctionSignatureType T>
		inline constexpr std::array<std::reference_wrapper<const nox::reflection::Type>, nox::function_args_length_v<T>> GetArgumentTypeList()noexcept;

		template<class T>
		inline constexpr const Type& GetOwnerType()noexcept;

		/// @brief const / volatile / 参照の付き方 (12通り) の番号
		[[nodiscard]] inline constexpr std::uint32_t GetModifierIndex(const bool is_const, const bool is_volatile, const bool is_lvalue_reference, const bool is_rvalue_reference)noexcept
		{
			return (is_const ? 1u : 0u) + (is_volatile ? 2u : 0u) + (is_lvalue_reference ? 4u : 0u) + (is_rvalue_reference ? 8u : 0u);
		}

		template<class T> requires(std::is_default_constructible_v<T>&& requires{ []()constexpr noexcept->void {T* _ = new T(); }(); })
			inline constexpr void* CreateObject() noexcept(noexcept(new T()))
		{
			return static_cast<void*>(const_cast<std::remove_extent_t<std::remove_cv_t<T>>*>(new T()));
		}

		template<class T>
		inline constexpr void* CreateObject() noexcept
		{
			return nullptr;
		}

		template<class T> requires(
			std::is_default_constructible_v<T>&& 
			requires(T* p) { std::construct_at(p); })
			inline constexpr void* ConstructAt(T* const storage)	noexcept(noexcept(std::construct_at(storage)))
		{
			return std::construct_at(storage);
		}

		// 生成不可能な型は nullptr を返す
		template<class T>
		inline constexpr void* ConstructAt(T* const)noexcept
		{
			return nullptr;
		}

		template<class T> requires(std::is_destructible_v<T> && requires(T* p) { std::destroy_at(p); })
			inline constexpr void DestroyAt(T* const storage) noexcept(noexcept(std::destroy_at(storage)))
		{
			std::destroy_at(storage);
		}

		template<class T>
		inline constexpr void DestroyAt(T* const storage)noexcept
		{
			return;
		}
	}

	class IType
	{

	};

	/// @brief		汎用型情報
	/// @details	const / volatile / 参照を外した型は持つが、付けた型は持たない。
	///				付けた型も持つと互いに参照し合い、1つの型を使うだけで12通りの型情報が全て実体化される。
	///				付けた型の情報は nox::reflection::Typeof<const T>() のように直接取る
	class Type : public nox::reflection::IType
	{
	protected:
		[[nodiscard]] inline constexpr explicit Type(const nox::reflection::detail::TypeDesc& desc)noexcept:
			argument_length_(desc.argument_length),
			kind_(desc.kind),
			attribute_flags_(desc.attribute_flags),
			array_rank_(desc.array_rank),
			convertible_mask_(desc.convertible_mask),
			array_extent_(desc.array_extent),
			size_(desc.size),
			alignment_(desc.alignment),
			name_(desc.name),
			create_object_(desc.create_object),
			create_object_placement_(desc.create_object_placement),
			destroy_at_(desc.destroy_at),
			get_argument_type_list_(desc.get_argument_type_list),
			remove_pointer_type_(desc.remove_pointer_type),
			result_type_(desc.result_type),
			remove_element_type_(desc.remove_element_type),
			remove_all_element_type_(desc.remove_all_element_type),
			type_(desc.underlying_type),
			remove_const_type_(desc.remove_const_type),
			remove_volatile_type_(desc.remove_volatile_type),
			remove_reference_type_(desc.remove_reference_type),
			remove_all_modifiers_type_(desc.remove_all_modifiers_type),
			owner_type_(desc.owner_type)
		{
		}

		inline constexpr Type(const Type&)noexcept = delete;
		inline constexpr Type(Type&&)noexcept = delete;
		inline constexpr Type& operator=(const Type&)noexcept = delete;

	public:
		/// @brief		toへ変換可能かどうか
		/// @details	同じ型か、const / volatile / 参照だけが違う型どうしだけを調べる (intからfloatや、派生クラスから基底クラスへの変換はfalse)。
		///				修飾だけが違うときの答えは std::is_convertible と同じ
		inline constexpr bool	IsConvertible(const Type& to)const noexcept
		{
			if (*this == to)
			{
				return IsValid();
			}

			if (GetUnmodifiedType() != to.GetUnmodifiedType())
			{
				return false;
			}

			const Type& to_value = to.IsReference() ? to.remove_reference_type_ : to;
			const std::uint32_t index = nox::reflection::detail::GetModifierIndex(
				to_value.IsConstQualified(), to_value.IsTypeAttributeFlag(TypeAttributeFlag::Volatile), to.IsLValueReference(), to.IsRValueReference());
			return ((convertible_mask_ >> index) & 1u) != 0u;
		}

		/// @brief 変換可能かどうか
		template<class T>
		inline constexpr bool	IsConvertible()const noexcept;

#pragma region アクセサ
		/// @brief 型の名前を取得
		[[nodiscard]] inline	constexpr std::string_view GetTypeName()const noexcept { return name_; }

		/// @brief 型のサイズを取得
		[[nodiscard]] inline	constexpr std::uint32_t GetTypeSize()const noexcept { return size_; }

		/// @brief アライメントを取得
		[[nodiscard]] inline	constexpr std::uint32_t GetAlignmentOf()const noexcept { return alignment_; }

		/// @brief タイプ識別を取得
		[[nodiscard]] inline	constexpr TypeKind	GetTypeKind()const noexcept { return kind_; }

		/// @brief タイプ属性を取得
		[[nodiscard]] inline	constexpr nox::reflection::TypeAttributeFlag GetTypeAttributeFlags()const noexcept { return attribute_flags_; }

		/// @brief 配列の次元数を取得
		[[nodiscard]] inline constexpr std::uint16_t GetArrayRank()const noexcept { return array_rank_; }

		/// @brief 配列の要素数を取得
		[[nodiscard]] inline constexpr std::uint32_t GetArrayExtent() const noexcept { return array_extent_; }

		/// @brief タイプ属性を保持しているかチェック
		/// @param flag タイプ属性
		/// @return 保持しているかどうか
		[[nodiscard]] inline	constexpr bool	IsTypeAttributeFlag(const nox::reflection::TypeAttributeFlag flag)const noexcept { return util::IsBitAnd(attribute_flags_, flag); }

		/// @brief ポインタ型を取り除いた型を取得
		[[nodiscard]] inline constexpr const Type& GetRemovePointerType()const noexcept { return remove_pointer_type_; }

		/// @brief ポインタ、参照型を取り除いた型を取得
		[[nodiscard]] inline constexpr const Type& GetPointeeType()const noexcept 
		{ 
			if (IsPointer())
			{
				return remove_pointer_type_;
			}
			else if (IsReference())
			{
				return remove_reference_type_;
			}
			return GetInvalidType();
		}

		/// @brief 配列型から次元を除去した型を取得
		[[nodiscard]] inline constexpr const Type& GetRemoveExtentType()const noexcept { return remove_element_type_; }

		/// @brief 配列型から全ての次元を除去した型を取得
		[[nodiscard]] inline constexpr const Type& GetRemoveAllExtentType()const noexcept { return remove_all_element_type_; }

		/// @brief 基底型を取得
		[[nodiscard]] inline constexpr const Type& GetUnderlyingType()const noexcept { return type_; }

		/// @brief const を取り除いた型を取得
		[[nodiscard]] inline constexpr const Type& GetRemoveConstType()const noexcept { return remove_const_type_; }

		/// @brief volatile を取り除いた型を取得
		[[nodiscard]] inline constexpr const Type& GetRemoveVolatileType()const noexcept { return remove_volatile_type_; }

		/// @brief  参照型を取り除いた型を取得
		[[nodiscard]] inline constexpr const Type& GetRemoveReferenceType()const noexcept { return remove_reference_type_; }

		/// @brief 全ての修飾子を取り除いた型を取得
		[[nodiscard]] inline constexpr const Type& GetRemoveAllModifiersType()const noexcept { return remove_all_modifiers_type_; }

		/// @brief オーナー型を取得
		[[nodiscard]] inline constexpr const Type& GetOwnerType()const noexcept { return owner_type_; }

		/// @brief 指定次元の配列の要素数を取得
		/// @param index 次元数
		/// @return 要素数
		[[nodiscard]] inline constexpr std::uint32_t GetArrayExtent(std::uint32_t index) const noexcept
		{
			if (index >= array_rank_)
			{
				return 0;
			}

			const Type* type = &remove_element_type_;
#pragma warning(push)
#pragma warning(disable: 4296)
#pragma warning(disable: 6295)
			for (; index >= 0; --index, type = &type->remove_element_type_)
			{
				if (type->IsBoundedArray() == false)
				{
					return 0;
				}
			}
#pragma warning(pop)

			return type->array_extent_;
		}

		/// @brief 関数の戻り値の型を取得
		[[nodiscard]] inline constexpr const Type& GetResultType()const noexcept { return result_type_; }

		[[nodiscard]] inline constexpr std::uint8_t GetArgumentLength()const noexcept { return argument_length_; }
		[[nodiscard]] inline constexpr const Type& GetArgumentType(const std::uint32_t index)const noexcept
		{
			if (index < GetArgumentLength())
			{
				return GetArgumentTypeList()[index];
			}
			return nox::reflection::GetInvalidType();
		}

		[[nodiscard]] inline constexpr bool IsValid()const noexcept { return kind_ != nox::reflection::TypeKind::Unknown; }

		/// @brief 関数の引数型情報リストを取得
		[[nodiscard]] inline constexpr std::span<const std::reference_wrapper<const nox::reflection::Type>> GetArgumentTypeList()const noexcept { return this->get_argument_type_list_(*this); }

		/// @brief new演算子でオブジェクトを生成
		/// @details	修飾子が付与された型の場合、修飾子を除いた型で生成する
		/// @return 成功した場合はオブジェクトのポインタ、失敗した場合はnullptr
		[[nodiscard]] inline constexpr void* CreateObject()const noexcept { return create_object_(); }


		/// @brief 配置new演算子でオブジェクトを生成
		/// @param buffer 配置先のバッファ
		/// @details	修飾子が付与された型の場合、修飾子を除いた型で生成する
		/// @return 成功した場合はオブジェクトのポインタ、失敗した場合はnullptr
		[[nodiscard]] inline constexpr void* CreateObject(std::span<std::uint8_t> buffer)const noexcept
		{
			if (buffer.size() >= size_)
			{
				return create_object_placement_(buffer.data());
			}
			else
			{
				return nullptr;
			}
		}

#pragma endregion

#pragma region 型の特性
		[[nodiscard]] inline	constexpr	bool IsClass()const noexcept { return kind_ == TypeKind::Class; }
		[[nodiscard]] inline	constexpr	bool IsUnion()const noexcept { return kind_ == TypeKind::Union; }
		[[nodiscard]] inline	constexpr	bool IsFloating()const noexcept { return kind_ == TypeKind::Float || kind_ == TypeKind::Double; }
		[[nodiscard]] inline	constexpr	bool IsEnum()const noexcept { return kind_ == TypeKind::Enum || kind_ == TypeKind::ScopedEnum; }
		[[nodiscard]] inline	constexpr	bool IsScopedEnum()const noexcept { return kind_ == TypeKind::ScopedEnum; }
		[[nodiscard]] inline	constexpr	bool	IsChar8()const noexcept { return kind_ == TypeKind::Char8; }
		[[nodiscard]] inline	constexpr	bool	IsArray()const noexcept { return IsBoundedArray() || IsUnboundedArray(); }
		[[nodiscard]] inline	constexpr	bool	IsBoundedArray()const noexcept { return kind_ == TypeKind::Array; }
		[[nodiscard]] inline	constexpr	bool	IsUnboundedArray()const noexcept { return kind_ == TypeKind::UnboundedArray; }

#pragma endregion

#pragma region Attribute
		[[nodiscard]] inline	constexpr	bool	IsConstQualified()const noexcept { return nox::util::IsBitAnd(attribute_flags_, TypeAttributeFlag::Const); }
		[[nodiscard]] inline	constexpr	bool	IsPointer()const noexcept { return kind_ == TypeKind::Pointer; }
		[[nodiscard]] inline	constexpr	bool	IsReference()const noexcept { return IsLValueReference() || IsRValueReference(); }
		[[nodiscard]] inline	constexpr	bool	IsLValueReference()const noexcept { return kind_ == TypeKind::LValueReference; }
		[[nodiscard]] inline	constexpr	bool	IsRValueReference()const noexcept { return kind_ == TypeKind::RValueReference; }
		[[nodiscard]] inline	constexpr	bool	IsInterface()const noexcept { return nox::util::IsBitAnd(attribute_flags_, TypeAttributeFlag::Interface); }

#pragma endregion

#pragma region operator
		//	[[nodiscard]] inline constexpr bool operator =(const Type&)noexcept = delete;

		
		//	[[nodiscard]] inline constexpr bool operator !=(const Type& type)const noexcept { return !Equal(type); }
#pragma endregion

	protected:
		/// @brief const / volatile / 参照を全て外した型。元から付いていなければ自分自身
		[[nodiscard]] inline constexpr const Type& GetUnmodifiedType()const noexcept
		{
			return remove_all_modifiers_type_.IsValid() ? remove_all_modifiers_type_ : *this;
		}

		/// @brief 無駄に増やさないためのダミー
		static inline constexpr std::span<const std::reference_wrapper<const nox::reflection::Type>> GetArgumentTypeListInvalid([[maybe_unused]] const Type& self)noexcept
		{
			return {};
		}

	protected:
		/// @brief 関数型の引数の数
		const std::uint8_t argument_length_;

		/// @brief 型の識別
		const nox::reflection::TypeKind kind_;

		/// @brief 型属性
		const nox::reflection::TypeAttributeFlag attribute_flags_;

		/// @brief 配列の次元数
		const std::uint16_t array_rank_;

		/// @brief const / volatile / 参照だけが違う型への変換の可否。ビットの番号はGetModifierIndex()
		const std::uint16_t convertible_mask_;

		const std::uint32_t array_extent_;

		/// @brief 型のサイズ
		const std::uint32_t size_;

		/// @brief アライメントオフ
		const std::uint32_t alignment_;

		/// @brief		型名
		/// @details	コンパイル時に判断された名前なので使用は注意
		const std::string_view name_;

		/// @brief	インスタンス生成
		void*(*const create_object_)();

		/// @brief	インスタンス生成
		void*(*const create_object_placement_)(void* storage);

		/// @brief	インスタンス破棄
		void (* const destroy_at_)(void* storage);

		/// @brief 関数型の引数の型情報リスト取得関数
		std::span<const std::reference_wrapper<const nox::reflection::Type>>(*const get_argument_type_list_)(const Type&)noexcept;

		/// @brief add_pointer_t
		const nox::reflection::Type& remove_pointer_type_;
		/// @brief 関数の戻り値の型
		const nox::reflection::Type& result_type_;
		/// @brief 配列型から次元を除去した型
		const nox::reflection::Type& remove_element_type_;
		/// @brief 配列型から全ての次元を除去した型
		const nox::reflection::Type& remove_all_element_type_;
		/// @brief 基底型 enumの場合など
		const nox::reflection::Type& type_;
		/// @brief remove_const_t
		const nox::reflection::Type& remove_const_type_;
		/// @brief remove_volatile_t
		const nox::reflection::Type& remove_volatile_type_;
		/// @brief remove_reference_t
		const nox::reflection::Type& remove_reference_type_;
		/// @brief remove_all_modifiers_t
		const nox::reflection::Type& remove_all_modifiers_type_;
		/// @brief 関数のクラスの型
		const nox::reflection::Type& owner_type_;
	};

	namespace detail
	{
		/// @brief コンパイル時無効型
		class CompileTimeInvalidType final : public nox::reflection::Type
		{
		public:
			inline constexpr CompileTimeInvalidType()noexcept :
				nox::reflection::Type(
					nox::reflection::detail::TypeDesc{
						.kind = TypeKind::Unknown,
						.attribute_flags = TypeAttributeFlag::None,
						.size = 0,
						.alignment = 0,
						.array_rank = 0,
						.array_extent = 0,
						.name = "",
						.create_object = +[]()constexpr->void* {return nullptr; },
						.create_object_placement = +[](void*)constexpr->void* {return nullptr; },
						.destroy_at = +[](void*)constexpr->void {},
						.convertible_mask = 0,
						.argument_length = 0,
						.get_argument_type_list = &Type::GetArgumentTypeListInvalid,
						.remove_pointer_type = *this,
						.result_type = *this,
						.remove_element_type = *this,
						.remove_all_element_type = *this,
						.underlying_type = *this,
						.remove_const_type = *this,
						.remove_volatile_type = *this,
						.remove_reference_type = *this,
						.remove_all_modifiers_type = *this,
						.owner_type = *this
					})
			{
			}
		};
		
		template<class T>
		class TypeImpl : public Type
		{
			inline static consteval std::uint32_t SafeSizeof()noexcept
			{
				if constexpr (nox::is_complete_v<T>)
				{
					return sizeof(T);
				}
				else
				{
					return 0;
				}
			}

			inline static consteval std::uint32_t SafeAlignmentOf()noexcept
			{
				if constexpr (nox::is_complete_v<T>)
				{
					return std::alignment_of_v<T>;
				}
				else
				{
					return 0;
				}
			}
		public:
			inline constexpr explicit TypeImpl(
				const std::uint8_t argument_length = 0,
				std::span<const std::reference_wrapper<const nox::reflection::Type>>(* const get_argument_type_list)(const nox::reflection::Type& self)noexcept = &Type::GetArgumentTypeListInvalid
			)noexcept :
				nox::reflection::Type(
					nox::reflection::detail::TypeDesc{
						.kind = nox::reflection::GetTypeKind<T>(),
						.attribute_flags = nox::reflection::GetTypeAttributeFlags<T>(),
						.size = SafeSizeof(),
						.alignment = SafeAlignmentOf(),
						.array_rank = std::rank_v<T>,
						.array_extent = std::extent_v<T>,
						.name = nox::util::GetTypeName<T>(),
						.create_object = &CreateObject,
						.create_object_placement = &TypeImpl::ConstructAt,
						.destroy_at = &TypeImpl::DestroyAt,
						.convertible_mask = MakeConvertibleMask(),
						.argument_length = argument_length,
						.get_argument_type_list = get_argument_type_list,
						.remove_pointer_type = nox::reflection::detail::GetRemovePointerType<T>(),
						.result_type = nox::reflection::detail::GetResultType<T>(),
						.remove_element_type = nox::reflection::detail::GetRemoveExtentType<T>(),
						.remove_all_element_type = nox::reflection::detail::GetRemoveAllExtentType<T>(),
						.underlying_type = nox::reflection::detail::GetUnderlyingType<T>(),
						.remove_const_type = nox::reflection::detail::GetRemoveConstType<T>(),
						.remove_volatile_type = nox::reflection::detail::GetRemoveVolatileType<T>(),
						.remove_reference_type = nox::reflection::detail::GetRemoveReferenceType<T>(),
						.remove_all_modifiers_type = nox::reflection::detail::GetRemoveAllModifiersType<T>(),
						.owner_type = nox::reflection::detail::GetOwnerType<T>()
					})
			{
			}
		private:
			[[nodiscard]] static inline constexpr void* CreateObject()
			{
				return nox::reflection::detail::CreateObject<T>();
			}

			static inline constexpr void* ConstructAt(void* const storage)//noexcept(noexcept(nox::reflection::detail::ConstructAt(static_cast<std::conditional_t<std::is_array_v<T>, std::decay_t<T>, std::add_pointer_t<T>>>(storage))))
			{
				return nox::reflection::detail::ConstructAt(static_cast<std::conditional_t<std::is_array_v<T>, std::decay_t<T>, std::add_pointer_t<T>>>(storage));
			}

			static inline constexpr void DestroyAt(void*const)
		//		noexcept(noexcept(nox::reflection::detail::DestroyAt(static_cast<std::conditional_t<std::is_array_v<T>, std::decay_t<T>, std::add_pointer_t<T>>>(object))))
			{
//				nox::reflection::detail::DestroyAt(static_cast<std::conditional_t<std::is_array_v<T>, std::decay_t<T>, std::add_pointer_t<T>>>(object));
			}

			/// @brief Toへ変換できるなら、Toの修飾に当たるビットを立てる
			template<class To>
			[[nodiscard]] static consteval std::uint32_t MakeConvertibleBit()noexcept
			{
				using Value = std::remove_reference_t<To>;
				return std::is_convertible_v<T, To>
					? 1u << nox::reflection::detail::GetModifierIndex(std::is_const_v<Value>, std::is_volatile_v<Value>, std::is_lvalue_reference_v<To>, std::is_rvalue_reference_v<To>)
					: 0u;
			}

			/// @brief const / volatile / 参照を付け替えた型への変換の可否を並べる
			[[nodiscard]] static consteval std::uint16_t MakeConvertibleMask()noexcept
			{
				using V = std::remove_cvref_t<T>;
				return static_cast<std::uint16_t>(
					MakeConvertibleBit<V>() |
					MakeConvertibleBit<std::add_const_t<V>>() |
					MakeConvertibleBit<std::add_volatile_t<V>>() |
					MakeConvertibleBit<std::add_cv_t<V>>() |
					MakeConvertibleBit<std::add_lvalue_reference_t<V>>() |
					MakeConvertibleBit<std::add_lvalue_reference_t<std::add_const_t<V>>>() |
					MakeConvertibleBit<std::add_lvalue_reference_t<std::add_volatile_t<V>>>() |
					MakeConvertibleBit<std::add_lvalue_reference_t<std::add_cv_t<V>>>() |
					MakeConvertibleBit<std::add_rvalue_reference_t<V>>() |
					MakeConvertibleBit<std::add_rvalue_reference_t<std::add_const_t<V>>>() |
					MakeConvertibleBit<std::add_rvalue_reference_t<std::add_volatile_t<V>>>() |
					MakeConvertibleBit<std::add_rvalue_reference_t<std::add_cv_t<V>>>());
			}
		};

		template<nox::concepts::FunctionSignatureType T>
		class CompileTimeTypeFunction : public TypeImpl<T>
		{
		public:
			inline constexpr CompileTimeTypeFunction()noexcept :
				TypeImpl<T>(nox::function_args_length_v<T>, &GetArgumentTypeList),
				argument_type_table_(nox::reflection::detail::GetArgumentTypeList<T>())
			{
			}
			

		private:
			static inline constexpr std::span<const std::reference_wrapper<const nox::reflection::Type>> GetArgumentTypeList(const nox::reflection::Type& self)noexcept {
				const CompileTimeTypeFunction<T>& self_impl = static_cast<const CompileTimeTypeFunction<T>&>(self);
				return std::span(self_impl.argument_type_table_.data(), self_impl.argument_type_table_.size());
			}

		private:
			const std::array<std::reference_wrapper<const nox::reflection::Type>, nox::function_args_length_v<T>> argument_type_table_;
		};
	}

	namespace NOX_ATTR(nox::reflection::attr::IgnoreReflection()) detail
	{
		/// @brief 無効型
		constexpr nox::reflection::detail::CompileTimeInvalidType k_invalid_type{};

		template<class T>
		struct ReflectionTypeHolder;

		/// @brief 型情報保持構造体
		template<class T>
		struct ReflectionTypeHolder
		{
			static constexpr nox::reflection::detail::TypeImpl<T> value{};

			constexpr ReflectionTypeHolder() = delete;
			constexpr ~ReflectionTypeHolder() = delete;
		};

		template<nox::concepts::FunctionSignatureType T>
		struct ReflectionTypeHolder<T>
		{
			static constexpr nox::reflection::detail::CompileTimeTypeFunction<T> value{};

			constexpr ReflectionTypeHolder() = delete;
			constexpr ~ReflectionTypeHolder() = delete;
		};
	}
	
#pragma region 関数群
	inline constexpr const nox::reflection::Type& nox::reflection::GetInvalidType()noexcept
	{
		return nox::reflection::detail::k_invalid_type;
	}

	/// @brief 型情報を取得
	/// @tparam T 型
	/// @return 型情報
	template<class T>
	[[nodiscard]] inline	constexpr const nox::reflection::Type& Typeof()noexcept
	{
		return reflection::detail::ReflectionTypeHolder<T>::value;
	}
#pragma endregion
}

#pragma region Type実装部
template<class T>
inline constexpr bool	nox::reflection::Type::IsConvertible()const noexcept
{
	return IsConvertible(nox::reflection::Typeof<T>());
}

template<class T>
inline constexpr const nox::reflection::Type& nox::reflection::detail::GetRemovePointerType()noexcept
{
	if constexpr (std::is_pointer_v<T>)
	{
		return nox::reflection::detail::ReflectionTypeHolder<std::remove_pointer_t<T>>::value;
	}
	else
	{
		return nox::reflection::GetInvalidType();
	}
}

template<class T>
inline constexpr const nox::reflection::Type& nox::reflection::detail::GetResultType()noexcept
{
	if constexpr (nox::concepts::FunctionSignatureType<T> == true)
	{
		return nox::reflection::detail::ReflectionTypeHolder<nox::function_result_t<T>>::value;
	}
	else
	{
		return nox::reflection::GetInvalidType();
	}
}

template<class T>
inline constexpr const nox::reflection::Type& nox::reflection::detail::GetRemoveExtentType()noexcept
{
	if constexpr (std::is_array_v<T> == true)
	{
		return nox::reflection::detail::ReflectionTypeHolder<std::remove_extent_t<T>>::value;
	}
	else
	{
		return nox::reflection::GetInvalidType();
	}
}

template<class T>
inline constexpr const nox::reflection::Type& nox::reflection::detail::GetRemoveAllExtentType()noexcept
{
	if constexpr (std::is_unbounded_array_v<T> == true)
	{
		return reflection::detail::ReflectionTypeHolder<std::remove_all_extents_t<T>>::value;
	}
	else
	{
		return nox::reflection::GetInvalidType();
	}
}

template<class T>
inline constexpr const nox::reflection::Type& nox::reflection::detail::GetUnderlyingType()noexcept
{
	if constexpr (std::is_enum_v<T> == true)
	{
		return nox::reflection::detail::ReflectionTypeHolder<std::underlying_type_t<T>>::value;
	}
	else
	{
		return nox::reflection::GetInvalidType();
	}
}

template<class T>
inline constexpr const nox::reflection::Type& nox::reflection::detail::GetRemoveConstType()noexcept
{
	if constexpr (std::is_const_v<T> == true)
	{
		return nox::reflection::detail::ReflectionTypeHolder<std::remove_const_t<T>>::value;
	}
	else
	{
		return nox::reflection::GetInvalidType();
	}
}

template<class T>
inline constexpr const nox::reflection::Type& nox::reflection::detail::GetRemoveVolatileType()noexcept
{
	if constexpr (std::is_volatile_v<T> == true)
	{
		return nox::reflection::detail::ReflectionTypeHolder<std::remove_volatile_t<T>>::value;
	}
	else
	{
		return nox::reflection::GetInvalidType();
	}
}

template<class T>
inline constexpr const nox::reflection::Type& nox::reflection::detail::GetRemoveReferenceType()noexcept
{
	if constexpr (std::is_reference_v<T> == true)
	{
		return nox::reflection::detail::ReflectionTypeHolder<std::remove_reference_t<T>>::value;
	}
	else
	{
		return nox::reflection::GetInvalidType();
	}
}

template<class T>
inline constexpr const nox::reflection::Type& nox::reflection::detail::GetRemoveAllModifiersType()noexcept
{
	if constexpr (std::is_const_v<T> || std::is_volatile_v<T> || std::is_reference_v<T>)
	{
		return nox::reflection::detail::ReflectionTypeHolder<std::remove_cvref_t<T>>::value;
	}
	else
	{
		return nox::reflection::GetInvalidType();
	}
}

namespace nox::reflection::detail
{
	template<class TupleType, std::uint32_t... Indices>
	inline constexpr std::array<std::reference_wrapper<const nox::reflection::Type>, sizeof...(Indices)> GetArgumentTypeListImpl(std::integer_sequence<std::uint32_t, Indices...>)noexcept
	{
		return { (nox::reflection::detail::ReflectionTypeHolder<std::tuple_element_t<Indices, TupleType>>::value)... };
	}
}

template<nox::concepts::FunctionSignatureType T>
inline constexpr std::array<std::reference_wrapper<const nox::reflection::Type>, nox::function_args_length_v<T>> nox::reflection::detail::GetArgumentTypeList()noexcept
{
	return nox::reflection::detail::GetArgumentTypeListImpl<nox::function_args_tuple_t<T>>(std::make_integer_sequence<std::uint32_t, function_args_length_v<T>>{});
}

template<class T>
inline constexpr const nox::reflection::Type& nox::reflection::detail::GetOwnerType()noexcept
{
	if constexpr (std::is_member_function_pointer_v<T> == true)
	{
		return nox::reflection::detail::ReflectionTypeHolder<nox::function_class_t<T>>::value;
	}
	else if constexpr (std::is_member_object_pointer_v<T> == true)
	{
		return nox::reflection::detail::ReflectionTypeHolder<nox::member_object_pointer_class_t<T>>::value;
	}
	else
	{
		return nox::reflection::GetInvalidType();
	}
}
#pragma endregion