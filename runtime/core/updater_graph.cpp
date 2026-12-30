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
#include	"world.h"

namespace nox
{
	namespace
	{
		/// @brief 1 tickの中で実行する段階のメソッドか (InitとTerminateは寿命の処理なので含めない)
		[[nodiscard]] inline constexpr bool IsTickTrigger(const nox::detail::updater_graph::NodeTrigger trigger)noexcept
		{
			using NodeTrigger = nox::detail::updater_graph::NodeTrigger;
			return trigger == NodeTrigger::Add || trigger == NodeTrigger::Update || trigger == NodeTrigger::Remove;
		}

		/// @brief 1 tickの中での段階の順番
		[[nodiscard]] inline constexpr nox::int32 GetTickOrder(const nox::detail::updater_graph::NodeTrigger trigger)noexcept
		{
			using NodeTrigger = nox::detail::updater_graph::NodeTrigger;
			return trigger == NodeTrigger::Add ? 0 : trigger == NodeTrigger::Update ? 1 : 2;
		}

		/// @brief RunAfter / RunBefore に書いた型が、このノードの型を指しているか。Serviceはinterfaceでも書ける
		[[nodiscard]] inline bool IsOrderTarget(const nox::reflection::Type& target, const nox::NodeDescriptor& node_descriptor, const nox::ServiceContainer& service_container)noexcept
		{
			if (&target == node_descriptor.type)
			{
				return true;
			}
			const nox::detail::ServiceBase* const service = service_container.Get(target);
			return service != nullptr && service == service_container.Get(*node_descriptor.type);
		}

		/// @brief afterのInitが引数で受け取るので、beforeを先に初期化するか
		[[nodiscard]] inline bool IsInitOrdered(const nox::NodeDescriptor& before, const nox::NodeDescriptor& after, const nox::ServiceContainer& service_container)
		{
			//	interfaceで受け取ることもあるので、型ではなく実体で比べる
			const nox::detail::ServiceBase* const service = service_container.Get(*before.type);
			return service != nullptr && &before != &after &&
				std::ranges::any_of(after.methods, [service, &service_container](const nox::detail::updater_graph::NodeMethod& method)
					{
						return method.trigger == nox::detail::updater_graph::NodeTrigger::Init &&
							std::ranges::any_of(method.accesses, [service, &service_container](const nox::detail::updater_graph::NodeAccess& access)
								{
									return access.source == nox::detail::updater_graph::NodeAccess::AccessSource::Service && service_container.Get(*access.type) == service;
								});
					});
		}
	}
}

void nox::UpdaterGraph::Add(const std::span<const nox::NodeDescriptor* const> node_descriptors)
{
	node_descriptors_.append_range(node_descriptors);
}

bool nox::UpdaterGraph::Build(nox::World& world, const nox::ServiceContainer& service_container)
{
	world_ = &world;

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
	NOX_ASSERT(std::ranges::adjacent_find(node_descriptors_, {}, [](const nox::NodeDescriptor* const node_descriptor)noexcept { return node_descriptor->type; }) == node_descriptors_.end(),
		u8"同じ型を2回登録しています");

	if (VerifyOrders(service_container) == false)
	{
		return false;
	}

	static constexpr std::array kTickStages{
		std::pair{ Stage::Add, nox::detail::updater_graph::NodeTrigger::Add },
		std::pair{ Stage::Update, nox::detail::updater_graph::NodeTrigger::Update },
		std::pair{ Stage::Remove, nox::detail::updater_graph::NodeTrigger::Remove },
	};
	nox::Vector<OrderedMethod> methods;
	for (const auto& [stage, trigger] : kTickStages)
	{
		if (CollectOrderedMethods(trigger, service_container, methods) == false)
		{
			return false;
		}
		for (const OrderedMethod& method : methods)
		{
			AddNode(stage, *method.node_descriptor, *method.method, world, service_container);
		}
	}

	if (SortByInitOrder(service_container) == false)
	{
		return false;
	}
	for (const nox::NodeDescriptor* const node_descriptor : node_descriptors_)
	{
		AddMethods(Stage::Init, nox::detail::updater_graph::NodeTrigger::Init, *node_descriptor, world, service_container);
	}
	for (const nox::NodeDescriptor* const node_descriptor : node_descriptors_ | std::views::reverse)
	{
		AddMethods(Stage::Terminate, nox::detail::updater_graph::NodeTrigger::Terminate, *node_descriptor, world, service_container);
	}

	NOX_INFO_LINE(nox::log_id::CoreCommon, u8"UpdaterGraph: ノード{0}個", static_cast<nox::uint32>(node_count));
	return true;
}

void nox::UpdaterGraph::Execute(const Stage stage)
{
	NOX_ASSERT(stage != Stage::Add && stage != Stage::Remove, u8"Add / Remove は、対象の行を渡して実行してください");
	UpdateEntityQueries();

	nox::detail::updater_graph::NodeFrameContext frame{};
	for (const Node& node : nodes_[nox::util::ToUnderlying(stage)])
	{
		if (node.entity_query_index == kInvalidIndex)
		{
			node.invoke(node.owner, node.args, frame);
		}
		else
		{
			ExecuteEntityNode(node);
		}
	}
}

void nox::UpdaterGraph::Execute(const Stage stage, const std::span<const nox::detail::updater_graph::EntityTransition> transitions)
{
	NOX_ASSERT(stage == Stage::Add || stage == Stage::Remove, u8"対象の行を渡して実行するのは、Add / Remove だけです");
	UpdateEntityQueries();

	std::array<void*, nox::detail::updater_graph::kMaxNodeAccessCount> args;
	for (const Node& node : nodes_[nox::util::ToUnderlying(stage)])
	{
		const EntityQuery& query = entity_queries_[node.entity_query_index];
		std::ranges::copy_n(node.args, static_cast<std::ptrdiff_t>(query.method->accesses.size()), args.begin());

		std::optional<nox::EntityCommands> commands;
		if (node.command_buffer_index != kInvalidIndex)
		{
			commands.emplace(*world_, command_buffers_[node.command_buffer_index]);
		}

		for (const nox::detail::updater_graph::EntityTransition& transition : transitions)
		{
			//	Addは入ったとき、Removeは出るとき
			const bool is_before = query.Contains(transition.before);
			const bool is_after = query.Contains(transition.after);
			if (is_before == is_after || is_after != (stage == Stage::Add))
			{
				continue;
			}

			const nox::detail::updater_graph::ArchetypeRows rows = world_->GetArchetypeRows(transition.archetype_index);
			nox::detail::updater_graph::NodeFrameContext frame{ .row_count = transition.row_count, .commands = commands ? &*commands : nullptr };
			InvokeRows(node, query, query.archetypes[transition.archetype_index].column_offset,
				rows.chunks[transition.row / rows.chunk_capacity], transition.row % rows.chunk_capacity, args, frame);
		}
	}
}

void nox::UpdaterGraph::ExecuteEntityNode(const Node& node)
{
	const EntityQuery& query = entity_queries_[node.entity_query_index];

	std::array<void*, nox::detail::updater_graph::kMaxNodeAccessCount> args;
	std::ranges::copy_n(node.args, static_cast<std::ptrdiff_t>(query.method->accesses.size()), args.begin());

	std::optional<nox::EntityCommands> commands;
	if (node.command_buffer_index != kInvalidIndex)
	{
		commands.emplace(*world_, command_buffers_[node.command_buffer_index]);
	}

	for (const QueryArchetype& archetype : query.archetypes)
	{
		const nox::detail::updater_graph::ArchetypeRows rows = world_->GetArchetypeRows(archetype.archetype_index);
		for (nox::uint32 first_row = 0u, chunk = 0u; first_row < rows.row_count; first_row += rows.chunk_capacity, ++chunk)
		{
			nox::detail::updater_graph::NodeFrameContext frame{
				.row_count = std::min(rows.chunk_capacity, rows.row_count - first_row),
				.commands = commands ? &*commands : nullptr };
			InvokeRows(node, query, archetype.column_offset, rows.chunks[chunk], 0u, args, frame);
		}
	}
}

void nox::UpdaterGraph::InvokeRows(const Node& node, const EntityQuery& query, const nox::uint32 column_offset, std::byte* const chunk, const nox::uint32 row, const std::span<void*> args, nox::detail::updater_graph::NodeFrameContext& frame)
{
	const nox::detail::updater_graph::ArchetypeColumn* const columns = query.columns.data() + column_offset;
	for (std::size_t i = 0u; i < query.row_args.size(); ++i)
	{
		args[query.row_args[i]] = chunk + columns[i].offset + static_cast<std::size_t>(row) * columns[i].size;
	}

	//	EntityLogicのthisは、引数の並びの最後にある。EntitySystemでは使わない
	const std::size_t access_count = query.method->accesses.size();
	node.invoke(access_count != 0u ? args[access_count - 1u] : nullptr, args.data(), frame);
}

void nox::UpdaterGraph::UpdateEntityQueries()
{
	const nox::uint32 archetype_count = world_ != nullptr ? world_->GetArchetypeCount() : 0u;
	for (; checked_archetype_count_ < archetype_count; ++checked_archetype_count_)
	{
		const std::span<const nox::ComponentId> component_ids = world_->GetComponentIdList(checked_archetype_count_);
		const auto contains = [component_ids](const nox::ComponentId component_id)noexcept
			{
				return std::ranges::binary_search(component_ids, component_id);
			};

		for (EntityQuery& query : entity_queries_)
		{
			const QueryArchetype archetype{
				.archetype_index = checked_archetype_count_,
				.column_offset = static_cast<nox::uint32>(query.columns.size()),
				.has_required = std::ranges::all_of(query.required_ids, contains),
				.has_excluded = std::ranges::any_of(query.excluded_ids, contains) };

			//	Add / Removeでは、付け外しの途中のArchetypeとも比べるので、一致しないものも残す
			const bool is_matched = archetype.has_required && archetype.has_excluded == false;
			if (is_matched || query.method->trigger != nox::detail::updater_graph::NodeTrigger::Update)
			{
				query.archetypes.emplace_back(archetype);
			}
			if (is_matched == false)
			{
				continue;
			}

			for (const nox::uint32 arg_index : query.row_args)
			{
				const nox::detail::updater_graph::NodeAccess& access = query.method->accesses[arg_index];
				if (access.source == nox::detail::updater_graph::NodeAccess::AccessSource::Entity)
				{
					query.columns.emplace_back(nox::detail::updater_graph::ArchetypeColumn{ .offset = 0u, .size = static_cast<nox::uint32>(sizeof(nox::Entity)) });
				}
				else
				{
					query.columns.emplace_back(world_->GetArchetypeColumn(checked_archetype_count_, nox::detail::GetComponentId(*access.type)));
				}
			}
		}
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
			return std::ranges::any_of(remaining, [node_descriptor, &service_container](const nox::NodeDescriptor* const other)
				{
					return IsInitOrdered(*other, *node_descriptor, service_container);
				});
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

bool nox::UpdaterGraph::VerifyOrders(const nox::ServiceContainer& service_container)const
{
	//	(自分の型, 相手の型) の組ごとに、辺を1本でも張れるか、段階の順番で既に満たされているかを調べる
	const auto is_satisfied = [this, &service_container](const nox::NodeDescriptor& node_descriptor, const nox::reflection::Type& target)
		{
			for (const nox::NodeDescriptor* const other : node_descriptors_)
			{
				if (IsOrderTarget(target, *other, service_container) == false)
				{
					continue;
				}

				for (const nox::detail::updater_graph::NodeMethod& method : node_descriptor.methods)
				{
					for (const nox::detail::updater_graph::NodeOrder& order : method.orders)
					{
						if (order.type != &target)
						{
							continue;
						}

						const bool is_after = order.kind == nox::detail::updater_graph::OrderKind::After;
						const bool is_found = std::ranges::any_of(other->methods, [&method, is_after](const nox::detail::updater_graph::NodeMethod& other_method)noexcept
							{
								if (IsTickTrigger(other_method.trigger) == false)
								{
									return false;
								}
								const nox::int32 self_order = GetTickOrder(method.trigger);
								const nox::int32 other_order = GetTickOrder(other_method.trigger);
								return is_after ? other_order <= self_order : self_order <= other_order;
							});
						if (is_found)
						{
							return true;
						}
					}
				}
			}
			return false;
		};

	bool is_valid = true;
	for (const nox::NodeDescriptor* const node_descriptor : node_descriptors_)
	{
		for (const nox::detail::updater_graph::NodeMethod& method : node_descriptor->methods)
		{
			for (const nox::detail::updater_graph::NodeOrder& order : method.orders)
			{
				if (is_satisfied(*node_descriptor, *order.type) == false)
				{
					NOX_ERROR_LINE(nox::log_id::CoreCommon, u8"RunAfter / RunBefore の相手が登録されていないか、順番を付けられるメソッドを持っていません: {0} -> {1}", node_descriptor->type->GetTypeName(), order.type->GetTypeName());
					is_valid = false;
				}
			}
		}
	}
	return is_valid;
}

bool nox::UpdaterGraph::IsOrdered(const OrderedMethod& before, const OrderedMethod& after, const nox::ServiceContainer& service_container)
{
	const auto has_order = [&service_container](const OrderedMethod& self, const OrderedMethod& target, const nox::detail::updater_graph::OrderKind kind)
		{
			return std::ranges::any_of(self.method->orders, [&service_container, &target, kind](const nox::detail::updater_graph::NodeOrder& order)
				{
					return order.kind == kind && IsOrderTarget(*order.type, *target.node_descriptor, service_container);
				});
		};
	return has_order(after, before, nox::detail::updater_graph::OrderKind::After) || has_order(before, after, nox::detail::updater_graph::OrderKind::Before);
}

bool nox::UpdaterGraph::CollectOrderedMethods(const nox::detail::updater_graph::NodeTrigger trigger, const nox::ServiceContainer& service_container, nox::Vector<OrderedMethod>& methods)const
{
	//	型名の順、同じ型の中はメソッド名の順に並べる
	nox::Vector<OrderedMethod> remaining;
	for (const nox::NodeDescriptor* const node_descriptor : node_descriptors_)
	{
		const std::size_t first = remaining.size();
		for (const nox::detail::updater_graph::NodeMethod& method : node_descriptor->methods)
		{
			if (method.trigger == trigger)
			{
				remaining.emplace_back(OrderedMethod{ .node_descriptor = node_descriptor, .method = &method });
			}
		}
		std::ranges::sort(remaining | std::views::drop(first), {}, [](const OrderedMethod& method)noexcept { return method.method->method_name; });
	}

	//	先に実行するものが残っていないものを、先頭から取り出していく
	methods.clear();
	methods.reserve(remaining.size());
	while (remaining.empty() == false)
	{
		const auto it = std::ranges::find_if(remaining, [&remaining, &service_container](const OrderedMethod& method)
			{
				return std::ranges::none_of(remaining, [&service_container, &method](const OrderedMethod& other) { return IsOrdered(other, method, service_container); });
			});
		if (it == remaining.end())
		{
			for (const OrderedMethod& method : remaining)
			{
				NOX_ERROR_LINE(nox::log_id::CoreCommon, u8"RunAfter / RunBefore が循環しているので、実行順を決められません: {0}", method.node_descriptor->type->GetTypeName());
			}
			return false;
		}
		methods.emplace_back(*it);
		remaining.erase(it);
	}
	return true;
}

void nox::UpdaterGraph::AddMethods(const Stage stage, const nox::detail::updater_graph::NodeTrigger trigger, const nox::NodeDescriptor& node_descriptor, nox::World& world, const nox::ServiceContainer& service_container)
{
	nox::Vector<const nox::detail::updater_graph::NodeMethod*> methods;
	for (const nox::detail::updater_graph::NodeMethod& method : node_descriptor.methods)
	{
		if (method.trigger == trigger)
		{
			methods.emplace_back(&method);
		}
	}
	std::ranges::sort(methods, {}, [](const nox::detail::updater_graph::NodeMethod* const method)noexcept { return method->method_name; });

	for (const nox::detail::updater_graph::NodeMethod* const method : methods)
	{
		AddNode(stage, node_descriptor, *method, world, service_container);
	}
}

void nox::UpdaterGraph::AddNode(const Stage stage, const nox::NodeDescriptor& node_descriptor, const nox::detail::updater_graph::NodeMethod& method, nox::World& world, const nox::ServiceContainer& service_container)
{
	using AccessSource = nox::detail::updater_graph::NodeAccess::AccessSource;

	const bool is_service = node_descriptor.owner_kind == nox::detail::updater_graph::NodeOwnerKind::Service;
	nox::detail::ServiceBase* const owner = is_service ? service_container.Get(*node_descriptor.type) : nullptr;
	if (is_service && owner == nullptr)
	{
		return;
	}

	const std::size_t args_offset = args_.size();
	nox::Vector<nox::uint32> row_args;
	bool has_commands = false;
	bool is_ready = true;
	for (const nox::detail::updater_graph::NodeAccess& access : method.accesses)
	{
		void* value = nullptr;
		switch (access.source)
		{
		case AccessSource::World:
		case AccessSource::Lookup:
			value = &world;
			break;
		case AccessSource::Service:
			if (nox::detail::ServiceBase* const service = service_container.Get(*access.type); service != nullptr)
			{
				value = service;
			}
			else if (access.is_optional == false)
			{
				//	参照で受け取るServiceが無いメソッドは呼ばない
				NOX_ASSERT(false, u8"引数のServiceが登録されていません。メソッド:{0} Service:{1}", method.method_name, access.type->GetTypeName());
				is_ready = false;
			}
			break;
		case AccessSource::Component:
		case AccessSource::Self:
		case AccessSource::Entity:
			row_args.emplace_back(static_cast<nox::uint32>(&access - method.accesses.data()));
			break;
		case AccessSource::Commands:
			has_commands = true;
			break;
		case AccessSource::Invalid:
			break;
		}
		args_.emplace_back(value);
	}
	if (is_ready == false)
	{
		return;
	}

	Node node{
		.invoke = method.invoke,
		.owner = owner,
		.args = args_.data() + args_offset,
		.entity_query_index = kInvalidIndex,
		.command_buffer_index = kInvalidIndex };
	if (is_service == false)
	{
		const auto to_component_ids = [](const std::span<const nox::reflection::Type* const> types)
			{
				nox::Vector<nox::ComponentId> component_ids;
				component_ids.reserve(types.size());
				for (const nox::reflection::Type* const type : types)
				{
					component_ids.emplace_back(nox::detail::GetComponentId(*type));
				}
				return component_ids;
			};

		node.entity_query_index = static_cast<nox::uint32>(entity_queries_.size());
		entity_queries_.emplace_back(EntityQuery{
			.method = &method,
			.required_ids = to_component_ids(method.required_types),
			.excluded_ids = to_component_ids(method.excluded_types),
			.row_args = std::move(row_args),
			.archetypes = {},
			.columns = {} });
	}
	if (has_commands)
	{
		node.command_buffer_index = static_cast<nox::uint32>(command_buffers_.size());
		command_buffers_.emplace_back();
	}
	nodes_[nox::util::ToUnderlying(stage)].emplace_back(node);
#if NOX_DEVELOP
	node_methods_[nox::util::ToUnderlying(stage)].emplace_back(OrderedMethod{ .node_descriptor = &node_descriptor, .method = &method });
#endif // NOX_DEVELOP
}

#if NOX_DEVELOP
nox::UpdaterGraph::OrderGraph nox::UpdaterGraph::CollectOrderGraph(const nox::ServiceContainer& service_container)const
{
	const auto is_ordered = [&service_container](const Stage stage, const OrderedMethod& before, const OrderedMethod& after)
		{
			switch (stage)
			{
			case Stage::Init:
				return IsInitOrdered(*before.node_descriptor, *after.node_descriptor, service_container);
			case Stage::Terminate:
				//	Initの逆順
				return IsInitOrdered(*after.node_descriptor, *before.node_descriptor, service_container);
			default:
				return IsOrdered(before, after, service_container);
			}
		};

	OrderGraph graph;
	nox::uint32 first_layer = 0u;
	for (std::size_t stage_index = 0u; stage_index < node_methods_.size(); ++stage_index)
	{
		const Stage stage = static_cast<Stage>(stage_index);
		const nox::Vector<OrderedMethod>& methods = node_methods_[stage_index];
		const nox::uint32 first_node = static_cast<nox::uint32>(graph.nodes.size());

		nox::uint32 next_layer = first_layer;
		for (nox::uint32 to = 0u; to < methods.size(); ++to)
		{
			//	実行する順に並んでいるので、先に実行するものは自分より前にしかいない
			nox::uint32 layer = first_layer;
			for (nox::uint32 from = 0u; from < to; ++from)
			{
				if (is_ordered(stage, methods[from], methods[to]))
				{
					graph.edges.emplace_back(OrderGraph::Edge{ .from = first_node + from, .to = first_node + to });
					layer = std::max(layer, graph.nodes[first_node + from].layer + 1u);
				}
			}

			graph.nodes.emplace_back(OrderGraph::Node{
				.type = methods[to].node_descriptor->type,
				.method_name = methods[to].method->method_name,
				.stage = stage,
				.layer = layer });
			next_layer = std::max(next_layer, layer + 1u);
		}
		first_layer = next_layer;
	}
	return graph;
}
#endif // NOX_DEVELOP
