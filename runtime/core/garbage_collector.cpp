//	Copyright (c) 2023-2026 noxitro
//	SPDX-License-Identifier: MIT

///	@file	garbage_collector.cpp
///	@brief	garbage_collector
#include	"pch.h"
#include	"garbage_collector.h"

#include	"node_descriptor.h"
#include	"object.h"

namespace
{
	//	impl_の差し替えと、managed_objects_を守る。Terminateと同時に手放されても解放済みのロックに触らないように、Implの外に置く
	constinit nox::Mutex g_managed_objects_lock;

	/// @brief 登録の後にまた参照されていなければ、破棄する
	/// @details デストラクタの中でほかのObjectが手放されて登録に来るので、g_managed_objects_lockを取ったまま呼ばない
	void DestroyIfUnreferenced(nox::Object& managed_object)
	{
		if (nox::detail::ObjectImpl::TryBeginDestroy(managed_object) == true)
		{
			delete &managed_object;
		}
	}
}

namespace nox::services
{
	class GarbageCollector::Impl
	{
	public:
		//	次のUpdateで破棄するObject。Init・Update・Terminateは同時に動かず、その中だけで触るので、ロックは要らない
		nox::Vector<std::reference_wrapper<class nox::Object>> destroy_objects_;
		//	前のUpdateより後に登録されたObject。g_managed_objects_lockで守る
		nox::Vector<std::reference_wrapper<class nox::Object>> managed_objects_;
	};
}

void	nox::services::GarbageCollector::Register(nox::Object& managed_object)noexcept
{
	{
		NOX_LOCAL_SCOPE(nox::ScopedLock{ g_managed_objects_lock });
		if (impl_ != nullptr)
		{
			impl_->managed_objects_.emplace_back(managed_object);
			return;
		}
	}

	DestroyIfUnreferenced(managed_object);
}

void	nox::services::GarbageCollector::Init()
{
	Impl* const impl = new Impl();

	NOX_LOCAL_SCOPE(nox::ScopedLock{ g_managed_objects_lock });
	impl_ = impl;
}

void	nox::services::GarbageCollector::Terminate()
{
	//	破棄したObjectが持っていた参照も連鎖して登録されるので、無くなるまで繰り返す
	while (impl_ != nullptr)
	{
		Update();

		Impl* finished = nullptr;
		{
			//	空を確かめるのとimpl_を外すのを、同じロックの中で行う。後から手放されたものは、手放した側がその場で破棄する
			NOX_LOCAL_SCOPE(nox::ScopedLock{ g_managed_objects_lock });
			if (impl_->destroy_objects_.empty() == true && impl_->managed_objects_.empty() == true)
			{
				finished = std::exchange(impl_, nullptr);
			}
		}
		delete finished;
	}
}

void	nox::services::GarbageCollector::Update()
{
	//	破棄したObjectが持っていた参照はmanaged_objects_に登録されるので、この繰り返しの間にdestroy_objects_は変わらない
	for (nox::Object& managed_object : impl_->destroy_objects_)
	{
		DestroyIfUnreferenced(managed_object);
	}
	impl_->destroy_objects_.clear();

	//	入れ替えるだけなので、一覧の領域は使い回される
	NOX_LOCAL_SCOPE(nox::ScopedLock{ g_managed_objects_lock });
	impl_->destroy_objects_.swap(impl_->managed_objects_);
}

const nox::NodeDescriptor& nox::services::GarbageCollector::GetNodeDescriptor()noexcept
{
	//	自分の Register(Object&) に隠れるので、基底の Register は修飾して書く
	return node_descriptor_v<
		ServiceBase::Register<kPhaseInit>,
		ServiceBase::Register<kPhaseUpdate>,
		ServiceBase::Register<kPhaseTerminate>
	>;
}