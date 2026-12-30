//	Copyright (c) 2023-2026 noxitro
//	SPDX-License-Identifier: MIT

///	@file	service_container.h
///	@brief	service_container
#pragma once

namespace nox
{
	namespace detail
	{
		class ServiceBase;
	}

	class WorldRegistery;

	/// @brief 登録したServiceを所有する。破棄するときに、登録と逆の順でServiceを破棄する
	class ServiceContainer final
	{
		friend class nox::WorldRegistery;
	public:
		ServiceContainer()noexcept = default;
		ServiceContainer(const ServiceContainer&)noexcept = delete;
		ServiceContainer(ServiceContainer&&)noexcept = delete;
		~ServiceContainer();

		template<std::derived_from<nox::detail::ServiceBase> Interface, std::derived_from<Interface> T>
			requires std::is_abstract_v<Interface> && std::is_default_constructible_v<T>
		inline	void Register()
		{
			Register(nox::reflection::Typeof<Interface>(), nox::reflection::Typeof<T>(), *new T(), &Destroy<T>);
		}

		template<std::derived_from<nox::detail::ServiceBase> T>
			requires std::is_default_constructible_v<T>
		inline	void Register()
		{
			Register(nox::reflection::Typeof<T>(), *new T(), &Destroy<T>);
		}

		template<std::derived_from<nox::detail::ServiceBase> T>
		inline T* Get()const noexcept
		{
			if constexpr (std::is_abstract_v<T>)
			{
				const auto it = interface_to_service_.find(&nox::reflection::Typeof<T>());
				if (it != interface_to_service_.end())
				{
					return static_cast<T*>(it->second);
				}
			}
			else
			{
				const auto it = services_.find(&nox::reflection::Typeof<T>());
				if (it != services_.end())
				{
					return static_cast<T*>(it->second);
				}
			}
			return nullptr;
		}

		/// @brief 型情報からServiceを取得する
		/// @param type Serviceの型か、登録したときのinterfaceの型
		/// @return 登録されていなければnullptr
		nox::detail::ServiceBase* Get(const nox::reflection::Type& type)const noexcept;

	private:
		using DestroyFunction = void(*)(nox::detail::ServiceBase&);

		template<class T>
		static void Destroy(nox::detail::ServiceBase& service)
		{
			delete static_cast<T*>(&service);
		}

		void Register(const nox::reflection::Type& interface_type, const nox::reflection::Type& service_type, nox::detail::ServiceBase& service, DestroyFunction destroy);
		void Register(const nox::reflection::Type& service_type, nox::detail::ServiceBase& service, DestroyFunction destroy);

	private:
		struct Entry final
		{
			nox::detail::ServiceBase* service;
			DestroyFunction destroy;
		};

		/// @brief 登録した順
		nox::Vector<Entry> entries_;
		nox::UnorderedMap<const nox::reflection::Type*, nox::detail::ServiceBase*> services_;
		nox::UnorderedMap<const nox::reflection::Type*, nox::detail::ServiceBase*> interface_to_service_;
	};
}