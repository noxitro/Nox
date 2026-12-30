//	Copyright (c) 2023-2026 noxitro
//	SPDX-License-Identifier: MIT

///	@file	garbage_collector.cpp
///	@brief	garbage_collector
#include	"pch.h"
#include	"garbage_collector.h"

#include	"node_descriptor.h"
#include	"object.h"

namespace nox::services
{
	class GarbageCollector::Impl
	{
	public:
		nox::Mutex mutex_;
		nox::Vector<std::reference_wrapper<class nox::Object>> destroy_objects_;
		nox::Vector<std::reference_wrapper<class nox::Object>> managed_objects_;
	};
}

void	nox::services::GarbageCollector::Register(nox::Object& managed_object)
{
	NOX_LOCAL_SCOPE(nox::ScopedLock{ impl_->mutex_ });
	impl_->managed_objects_.emplace_back(managed_object);
}

void	nox::services::GarbageCollector::Init()
{
	impl_ = new Impl();
}

void	nox::services::GarbageCollector::Terminate()
{
	delete impl_;
	impl_ = nullptr;
}

void	nox::services::GarbageCollector::Update()
{
	if (impl_->destroy_objects_.size() > 0)
	{
		for (nox::Object& managed_object : impl_->destroy_objects_)
		{
			nox::detail::ObjectImpl::Release(managed_object);
		}
		impl_->destroy_objects_.clear();
	}
	
	const auto result = std::ranges::remove_if(impl_->managed_objects_, +[](const nox::Object& managed_object)noexcept 
		{
			return nox::detail::ObjectImpl::GetRefCount(managed_object) < 0;
		});
	
	impl_->destroy_objects_.insert(impl_->destroy_objects_.end(), result.begin(), result.end());
	impl_->managed_objects_.erase(result.begin(), result.end());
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