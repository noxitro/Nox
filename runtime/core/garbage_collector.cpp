//	Copyright (c) 2023-2026 noxitro
//	SPDX-License-Identifier: MIT

///	@file	garbage_collector.cpp
///	@brief	garbage_collector
#include	"pch.h"
#include	"garbage_collector.h"

#include	"log_id.h"
#include	"node_descriptor.h"
#include	"object.h"

namespace
{
	/// @brief 登録の後にまた参照されていなければ、破棄する
	void DestroyIfUnreferenced(nox::Object& managed_object)
	{
		if (nox::detail::ObjectImpl::TryBeginDestroy(managed_object) == false)
		{
			return;
		}

		NOX_INFO_LINE(nox::log_id::CoreCommon, u8"delete this:{0}", managed_object.GetType().GetTypeName());
		delete &managed_object;
	}
}

namespace nox::services
{
	class GarbageCollector::Impl
	{
	public:
		nox::Mutex mutex_;
		//	次のUpdateで破棄するObject。Updateだけが触る
		nox::Vector<std::reference_wrapper<class nox::Object>> destroy_objects_;
		//	前のUpdateより後に登録されたObject。mutex_で守る
		nox::Vector<std::reference_wrapper<class nox::Object>> managed_objects_;
	};
}

void	nox::services::GarbageCollector::Register(nox::Object& managed_object)noexcept
{
	if (impl_ == nullptr)
	{
		DestroyIfUnreferenced(managed_object);
		return;
	}

	NOX_LOCAL_SCOPE(nox::ScopedLock{ impl_->mutex_ });
	impl_->managed_objects_.emplace_back(managed_object);
}

void	nox::services::GarbageCollector::Init()
{
	impl_ = new Impl();
}

void	nox::services::GarbageCollector::Terminate()
{
	//	破棄したObjectが持っていた参照も連鎖して登録されるので、無くなるまで繰り返す
	while (impl_->destroy_objects_.empty() == false || impl_->managed_objects_.empty() == false)
	{
		Update();
	}

	delete impl_;
	impl_ = nullptr;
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
	NOX_LOCAL_SCOPE(nox::ScopedLock{ impl_->mutex_ });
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