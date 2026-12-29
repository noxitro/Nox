//	Copyright (c) 2023-2026 noxitro
//	SPDX-License-Identifier: MIT

///	@file	updater_graph.cpp
///	@brief	updater_graph
#include	"pch.h"
#include	"updater_graph.h"

#include	"node_descriptor.h"
#include	"service.h"
#include	"service_container.h"
#include	"log_id.h"

void nox::UpdaterGraph::Add(const std::span<const nox::NodeDescriptor* const> node_descriptors)
{
	node_descriptors_.append_range(node_descriptors);
}

bool nox::UpdaterGraph::Build(nox::World& world, const nox::ServiceContainer& service_container)
{
	//	Node::argsがargs_の中を指すので、途中で確保し直さないように先に数える
	std::size_t node_count = 0u;
	std::size_t args_count = 0u;
	for (const nox::NodeDescriptor* const node_descriptor : node_descriptors_)
	{
		node_count += node_descriptor->methods.size();
		for (const nox::detail::updater_graph::NodeMethod& method : node_descriptor->methods)
		{
			args_count += method.accesses.size();
		}
	}
	args_.reserve(args_count);

	std::ranges::sort(node_descriptors_, {}, [](const nox::NodeDescriptor* const node_descriptor)noexcept
		{
			return node_descriptor->type->GetTypeName();
		});
	for (const nox::NodeDescriptor* const node_descriptor : node_descriptors_)
	{
		AddNodes(Stage::Update, nox::detail::updater_graph::NodeTrigger::Update, *node_descriptor, world, service_container);
	}

	if (SortByInitOrder(service_container) == false)
	{
		return false;
	}
	for (const nox::NodeDescriptor* const node_descriptor : node_descriptors_)
	{
		AddNodes(Stage::Init, nox::detail::updater_graph::NodeTrigger::Init, *node_descriptor, world, service_container);
	}
	for (const nox::NodeDescriptor* const node_descriptor : node_descriptors_ | std::views::reverse)
	{
		AddNodes(Stage::Terminate, nox::detail::updater_graph::NodeTrigger::Terminate, *node_descriptor, world, service_container);
	}

	NOX_INFO_LINE(nox::log_id::CoreCommon, u8"UpdaterGraph: ノード{0}個", static_cast<nox::uint32>(node_count));
	return true;
}

void nox::UpdaterGraph::Execute(const Stage stage)const
{
	nox::detail::updater_graph::NodeFrameContext frame{};
	for (const Node& node : nodes_[nox::util::ToUnderlying(stage)])
	{
		node.invoke(node.owner, node.args, frame);
	}
}

bool nox::UpdaterGraph::SortByInitOrder(const nox::ServiceContainer& service_container)
{
	//	型名の順に並んだものから、待つ相手が残っていないものを先頭から取り出していく
	nox::Vector<const nox::NodeDescriptor*> remaining = std::move(node_descriptors_);
	node_descriptors_.clear();
	node_descriptors_.reserve(remaining.size());

	const auto is_waiting = [&remaining, &service_container](const nox::NodeDescriptor* const node_descriptor)
		{
			for (const nox::detail::updater_graph::NodeMethod& method : node_descriptor->methods)
			{
				if (method.trigger != nox::detail::updater_graph::NodeTrigger::Init)
				{
					continue;
				}

				for (const nox::detail::updater_graph::NodeAccess& access : method.accesses)
				{
					if (access.source != nox::detail::updater_graph::NodeAccess::AccessSource::Service)
					{
						continue;
					}

					//	interfaceで受け取ることもあるので、型ではなく実体で比べる
					const nox::detail::ServiceBase* const service = service_container.Get(*access.type);
					const bool is_remaining = service != nullptr && std::ranges::any_of(remaining, [node_descriptor, service, &service_container](const nox::NodeDescriptor* const other)
						{
							return other != node_descriptor && service_container.Get(*other->type) == service;
						});
					if (is_remaining)
					{
						return true;
					}
				}
			}
			return false;
		};

	while (remaining.empty() == false)
	{
		const auto it = std::ranges::find_if_not(remaining, is_waiting);
		if (it == remaining.end())
		{
			for (const nox::NodeDescriptor* const node_descriptor : remaining)
			{
				NOX_ERROR_LINE(nox::log_id::CoreCommon, u8"Initの引数が循環しているので、初期化の順番を決められません: {0}", node_descriptor->type->GetTypeName());
			}
			return false;
		}
		node_descriptors_.emplace_back(*it);
		remaining.erase(it);
	}
	return true;
}

void nox::UpdaterGraph::AddNodes(const Stage stage, const nox::detail::updater_graph::NodeTrigger trigger, const nox::NodeDescriptor& node_descriptor, nox::World& world, const nox::ServiceContainer& service_container)
{
	nox::Vector<const nox::detail::updater_graph::NodeMethod*> methods;
	for (const nox::detail::updater_graph::NodeMethod& method : node_descriptor.methods)
	{
		if (method.trigger == trigger)
		{
			NOX_ASSERT(method.invoke != nullptr, u8"SystemとLogicの実行は未実装です: {0}", method.method_name);
			methods.emplace_back(&method);
		}
	}
	std::ranges::sort(methods, {}, [](const nox::detail::updater_graph::NodeMethod* const method)noexcept { return method->method_name; });

	nox::detail::ServiceBase* const owner = service_container.Get(*node_descriptor.type);
	for (const nox::detail::updater_graph::NodeMethod* const method : methods)
	{
		if (owner == nullptr || method->invoke == nullptr)
		{
			continue;
		}

		const std::size_t args_offset = args_.size();
		bool is_ready = true;
		for (const nox::detail::updater_graph::NodeAccess& access : method->accesses)
		{
			if (access.source == nox::detail::updater_graph::NodeAccess::AccessSource::World)
			{
				args_.emplace_back(&world);
				continue;
			}

			nox::detail::ServiceBase* const service = service_container.Get(*access.type);
			if (service == nullptr && access.is_optional == false)
			{
				//	参照で受け取るServiceが無いメソッドは呼ばない
				NOX_ASSERT(false, u8"引数のServiceが登録されていません。メソッド:{0} Service:{1}", method->method_name, access.type->GetTypeName());
				is_ready = false;
			}
			args_.emplace_back(service);
		}

		if (is_ready)
		{
			nodes_[nox::util::ToUnderlying(stage)].emplace_back(Node{ .invoke = method->invoke, .owner = owner, .args = args_.data() + args_offset });
		}
	}
}
