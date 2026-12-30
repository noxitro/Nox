//	Copyright (c) 2023-2026 noxitro
//	SPDX-License-Identifier: MIT

#include	"pch.h"
#if NOX_DEVELOP
#include	"remote_system.g.h"
#include	"../../attribute_dev_common.h"
#include	"../../component.h"
#include	"../../scene_manager.h"
#include	"../../scene_view.h"
#include	"../editor_remote_server.h"
#include	"../net/dev_net_log_id.h"
#include	"../socket_stream_utility.h"
#include	"../../asset_manager.h"

namespace
{
	const char* ToAscii(nox::memory::InstanceType type) noexcept
	{
		switch (type)
		{
		case nox::memory::InstanceType::Object: return "Object";
		case nox::memory::InstanceType::Stl: return "Stl";
		case nox::memory::InstanceType::Other: return "Other";
		default: return "Unknown";
		}
	}

	const char* ToAscii(nox::memory::SegmentType type) noexcept
	{
		switch (type)
		{
		case nox::memory::SegmentType::Default: return "Default";
		case nox::memory::SegmentType::Boot: return "Boot";
		case nox::memory::SegmentType::Resource: return "Resource";
		case nox::memory::SegmentType::Render: return "Render";
		case nox::memory::SegmentType::Develop: return "Develop";
		default: return "Unknown";
		}
	}

	const char* ToAscii(nox::UpdaterGraph::Stage stage) noexcept
	{
		switch (stage)
		{
		case nox::UpdaterGraph::Stage::Init: return "Init";
		case nox::UpdaterGraph::Stage::Add: return "Add";
		case nox::UpdaterGraph::Stage::Update: return "Update";
		case nox::UpdaterGraph::Stage::Remove: return "Remove";
		case nox::UpdaterGraph::Stage::Terminate: return "Terminate";
		default: return "Unknown";
		}
	}

	void AppendAscii(std::u8string& text, const char* line, int length)
	{
		if (length <= 0)
		{
			return;
		}
		text.append(reinterpret_cast<const char8_t*>(line), static_cast<std::size_t>(length));
	}
}

auto nox::dev::editor_remote::AssetConvertQuery::GetExecuteHandler()noexcept -> Handler
{
	return []()
	{
	};
}

auto nox::dev::editor_remote::GetMainSceneView::GetExecuteHandler()noexcept -> Handler
{
	return [](nox::SceneManager& scene_manager, nox::dev::editor_remote::SceneViewInfo& response)
	{
		auto& scene_view = scene_manager.GetMainSceneView();
		auto window_handle = scene_view.GetWindow().GetNativeHandle();

		response.SetMainWindowHandle(reinterpret_cast<nox::intptr>(window_handle));
	};
}

auto nox::dev::editor_remote::SyncQuery::GetExecuteHandler()noexcept -> Handler
{
	return [](const nox::dev::editor_remote::SyncQuery& query, nox::dev::editor_remote::EditorRemoteServer& server, nox::dev::editor_remote::SyncResponse& response)
	{
		const nox::int64 remote_instance_id = query.GetRemoteInstanceId();
		NOX_ASSERT(remote_instance_id > 0, u8"Editor owned remote instance id must be positive. id:{0}", remote_instance_id);
		response.SetRemoteInstanceId(remote_instance_id);

		if (nox::Object* const registered_object = server.FindRemoteInstance(remote_instance_id))
		{
			nox::Object* const managed_object = static_cast<nox::Object*>(registered_object);
			NOX_ASSERT(managed_object != nullptr, u8"Registered remote instance is not ManagedObject. id:{0}", remote_instance_id);
			if (managed_object != nullptr)
			{
				nox::dev::editor_remote::SetPropertiesFromBytes(query.GetPropertyByteBuffer(), *managed_object);
				response.SetApplied(true);
			}
			return;
		}

		const nox::reflection::ClassInfo* const class_info = nox::reflection::FindClassInfo(query.GetFqn());
		NOX_ASSERT(class_info != nullptr, u8"SyncQuery unknown type: {0}", query.GetFqn());
		if (class_info == nullptr)
		{
			response.SetApplied(false);
			return;
		}

		nox::IntrusivePtr<nox::Object> object;
		//if (class_info->GetType() == nox::reflection::Typeof<nox::EntityNode>())
		//{
		//	nox::IntrusivePtr<nox::EntityNode> entity_node = nox::EntityNode::Create(u8"");
		//	object = std::move(entity_node);
		//}
		//else
		//{
		//	NOX_ASSERT(class_info->IsSubclassOf<nox::Object>(), u"SyncQuery type must inherit Object: {0}", query.GetFqn());
		//	nox::Object* const created_object = static_cast<nox::Object*>(class_info->GetType().CreateObject());
		//	nox::Object* const managed_object = nox::reflection::AsCast<nox::Object*>(created_object);
		//	NOX_ASSERT(managed_object != nullptr, u"SyncQuery instance creation failed: {0}", query.GetFqn());
		//	object.Reset(managed_object);
		//}

		if (object == nullptr)
		{
			response.SetApplied(false);
			return;
		}

		/*if (nox::Node* const node = nox::reflection::AsCast<nox::Node*>(object.Get()))
		{
			node->SetApplication(application);
		}*/

		nox::dev::editor_remote::SetPropertiesFromBytes(query.GetPropertyByteBuffer(), *object.Get());
		server.RegisterEditorOwnedRemoteInstance(*object.Get(), remote_instance_id);
		response.SetApplied(true);
	};
}

auto nox::dev::editor_remote::AddEntityNodeQuery::GetExecuteHandler()noexcept -> Handler
{
	return []()
	{
		//nox::dev::editor_remote::EditorRemoteServer& server = world.GetBridgedService<nox::dev::editor_remote::EditorRemoteServer>();
		//nox::SceneNode& main_scene = world.GetSystem<nox::SceneManager>().GetMainScene();
		//const nox::int64 remote_instance_id = query.GetRemoteInstanceId();
		//NOX_ASSERT(remote_instance_id > 0, u"Editor owned EntityNode id must be positive. id:{0}", remote_instance_id);
		//auto response = nox::PlacementObject<nox::dev::editor_remote::AddEntityNodeResponse>::Construct(storage);
		//response->SetRemoteInstanceId(remote_instance_id);

		//nox::Object* registered_object = server.FindRemoteInstance(remote_instance_id);
		//nox::EntityNode* entity_node = registered_object != nullptr ? static_cast<nox::EntityNode*>(registered_object) : nullptr;
		//if (entity_node == nullptr)
		//{
		//	nox::IntrusivePtr<nox::EntityNode> created_entity_node = nox::EntityNode::Create(GetName());
		//	entity_node = created_entity_node.Get();
		//	entity_node->SetApplication(application);
		//	server.RegisterEditorOwnedRemoteInstance(*entity_node, remote_instance_id);
		//	response->SetCreated(true);
		//}
		//else
		//{
		//	entity_node->SetName(GetName());
		//}

		//nox::Node* parent = &main_scene;
		//const nox::int64 parent_remote_instance_id = GetParentRemoteInstanceId();
		//if (parent_remote_instance_id != 0)
		//{
		//	nox::Object* const parent_object = server.FindRemoteInstance(parent_remote_instance_id);
		//	parent = parent_object != nullptr ? static_cast<nox::Node*>(parent_object) : nullptr;
		//	NOX_ASSERT(parent != nullptr, u"Parent EntityNode was not registered. id:{0}", parent_remote_instance_id);
		//	if (parent == nullptr)
		//	{
		//		parent = &main_scene;
		//	}
		//}

		//main_scene.AddEntity(*entity_node, parent);
		//response->SetAttached(true);
		//return response;
	};
}

auto nox::dev::editor_remote::AddComponentQuery::GetExecuteHandler()noexcept -> Handler
{
	return []()
	{
		/*nox::dev::editor_remote::EditorRemoteServer& server = world.GetBridgedService<nox::dev::editor_remote::EditorRemoteServer>();
		const nox::int64 remote_instance_id = query.GetRemoteInstanceId();
		NOX_ASSERT(remote_instance_id > 0, u8"Editor owned Component id must be positive. id:{0}", remote_instance_id);
		auto response = nox::PlacementObject<nox::dev::editor_remote::AddComponentResponse>::Construct(storage);
		response->SetRemoteInstanceId(remote_instance_id);

		nox::Object* const entity_object = server.FindRemoteInstance(GetEntityNodeRemoteInstanceId());
		nox::EntityNode* const entity_node = entity_object != nullptr ? static_cast<nox::EntityNode*>(entity_object) : nullptr;
		NOX_ASSERT(entity_node != nullptr, u8"AddComponentQuery target EntityNode was not registered. id:{0}", GetEntityNodeRemoteInstanceId());
		if (entity_node == nullptr)
		{
			return response;
		}

		nox::Object* registered_object = server.FindRemoteInstance(remote_instance_id);
		nox::Component* component = registered_object != nullptr ? nox::reflection::AsCast<nox::Component*>(registered_object) : nullptr;
		if (component == nullptr)
		{
			const nox::reflection::ClassInfo* const class_info = nox::reflection::FindClassInfo(GetComponentTypeFqn());
			NOX_ASSERT(class_info != nullptr, u8"AddComponentQuery unknown component type: {0}", GetComponentTypeFqn());
			if (class_info == nullptr || class_info->IsSubclassOf<nox::Component>() == false)
			{
				return response;
			}

			if (class_info->GetType() == nox::reflection::Typeof<nox::Transform>())
			{
				component = entity_node->GetSameComponent(nox::reflection::Typeof<nox::Transform>());
				if (component == nullptr)
				{
					component = entity_node->CreateComponent<nox::Transform>();
				}
			}
			else
			{
				component = entity_node->CreateComponent(class_info->GetType());
			}
			if (component == nullptr)
			{
				return response;
			}

			server.RegisterRemoteInstance(*component, remote_instance_id);
			response->SetCreated(true);
		}

		nox::dev::editor_remote::SetPropertiesFromBytes(query.GetPropertyByteBuffer(), *component);
		response->SetAdded(component->IsValid());
		return response;*/
	};
}

auto nox::dev::editor_remote::DestroyEntityNodeQuery::GetExecuteHandler()noexcept -> Handler
{
	return []()
	{
		/*nox::dev::editor_remote::EditorRemoteServer& server = world.GetBridgedService<nox::dev::editor_remote::EditorRemoteServer>();
		nox::Object* const object = server.FindRemoteInstance(query.GetRemoteInstanceId());
		if (object == nullptr)
		{
			return nullptr;
		}

		nox::EntityNode* const entity_node = static_cast<nox::EntityNode*>(object);
		NOX_ASSERT(entity_node != nullptr, u8"DestroyEntityNodeQuery target is not EntityNode. id:{0}", query.GetRemoteInstanceId());
		if (entity_node == nullptr)
		{
			return nullptr;
		}

		UnregisterEntityComponents(server, *entity_node);
		world.GetSystem<nox::SceneManager>().GetMainScene().RemoveEntity(*entity_node);
		server.UnregisterRemoteInstance(query.GetRemoteInstanceId());
		return nullptr;*/
	};
}

auto nox::dev::editor_remote::AutoSyncQuery::GetExecuteHandler()noexcept -> Handler
{
	return [](const nox::dev::editor_remote::AutoSyncQuery& query, const nox::dev::editor_remote::EditorRemoteServer& server, nox::dev::editor_remote::AutoSyncResponse& response)
	{
		response.SetRemoteInstanceId(query.GetRemoteInstanceId());

		nox::Object* const object = server.FindRemoteInstance(query.GetRemoteInstanceId());
		nox::Object* const managed_object = object != nullptr ? static_cast<nox::Object*>(object) : nullptr;
		if (managed_object == nullptr)
		{
			response.SetExists(false);
			return;
		}

		std::array<nox::uint8, 2048> property_byte_buffer{};
		(void)nox::dev::editor_remote::GetPropertiesBytes(property_byte_buffer, *managed_object);
		response.SetExists(true);
		response.SetPropertyByteBuffer(property_byte_buffer);
	};
}

auto nox::dev::editor_remote::InvokeRuntimeActionQuery::GetExecuteHandler()noexcept -> Handler
{
	return [](const nox::dev::editor_remote::InvokeRuntimeActionQuery& query, const nox::dev::editor_remote::EditorRemoteServer& server, nox::dev::editor_remote::InvokeRuntimeActionResponse& response)
	{
		response.SetRemoteInstanceId(query.GetRemoteInstanceId());

		nox::Object* const object = server.FindRemoteInstance(query.GetRemoteInstanceId());
		if (object == nullptr)
		{
			response.SetInvoked(false);
			return;
		}

		const nox::reflection::ClassInfo* const class_info = nox::reflection::FindClassInfo(object->GetType());
		NOX_ASSERT(class_info != nullptr, u8"Action invoke target type is not registered. id:{0}", query.GetRemoteInstanceId());
		if (class_info == nullptr)
		{
			response.SetInvoked(false);
			return;
		}

		for (const nox::reflection::FunctionInfo& function_info : class_info->GetFunctionList())
		{
			if (function_info.GetFullName() != query.GetFunctionFullName())
			{
				continue;
			}
			if (function_info.GetAttribute<nox::attr::dev::Action>() == nullptr ||
				function_info.GetNonDefaultParamLength() != 0 ||
				function_info.IsNoReturn() == false)
			{
				NOX_ASSERT(false, u8"Invalid inspector action function: {0}", query.GetFunctionFullName());
				response.SetInvoked(false);
				return;
			}

			std::optional<std::monostate> invoke_result;
			if (function_info.IsStatic())
			{
				invoke_result = static_cast<const nox::reflection::detail::FunctionInfoImpl<void>&>(function_info).InvokeImpl(std::span<void*>{});
			}
			else
			{
				std::array<void*, 1> args = { object };
				invoke_result = static_cast<const nox::reflection::detail::FunctionInfoImpl<void>&>(function_info).InvokeImpl(args);
			}
			response.SetInvoked(invoke_result.has_value());
			return;
		}

		NOX_ASSERT(false, u8"Inspector action function was not found: {0}", query.GetFunctionFullName());
		response.SetInvoked(false);
	};
}

auto nox::dev::editor_remote::GetRuntimeDependencyGraphQuery::GetExecuteHandler()noexcept -> Handler
{
	return [](const nox::World& world, nox::dev::editor_remote::RuntimeDependencyGraphResponse& response)
	{
		//	応答の文字列の長さ (3072) に、終端の分を残す
		static constexpr std::size_t kMaxTextLength = 3071u;

		const nox::UpdaterGraph::OrderGraph graph = world.CollectOrderGraph();

		std::u8string text;
		text.reserve(kMaxTextLength);
		std::array<char, 512> line{};
		nox::uint32 dropped_line_count = 0u;
		//	Editorは1行ずつ読むので、入りきらない行は途中で切らずに、そこから後を全て捨てる
		const auto append_line = [&text, &line, &dropped_line_count](const int length)
			{
				const std::size_t line_length = static_cast<std::size_t>(std::max(length, 0));
				if (dropped_line_count != 0u || line_length >= line.size() || text.size() + line_length > kMaxTextLength)
				{
					++dropped_line_count;
					return;
				}
				AppendAscii(text, line.data(), length);
			};

		for (std::size_t i = 0u; i < graph.nodes.size(); ++i)
		{
			const nox::UpdaterGraph::OrderGraph::Node& node = graph.nodes[i];
			const std::string_view type_name = node.type->GetTypeName();
			append_line(std::snprintf(
				line.data(),
				line.size(),
				"NODE|n%zu|%.*s|%.*s|%s|%u\n",
				i,
				static_cast<int>(type_name.size()),
				type_name.data(),
				static_cast<int>(node.method_name.size()),
				node.method_name.data(),
				ToAscii(node.stage),
				static_cast<unsigned>(node.layer)));
		}
		for (const nox::UpdaterGraph::OrderGraph::Edge& edge : graph.edges)
		{
			append_line(std::snprintf(line.data(), line.size(), "EDGE|n%u|n%u|depends\n", static_cast<unsigned>(edge.from), static_cast<unsigned>(edge.to)));
		}

		if (dropped_line_count != 0u)
		{
			NOX_WARNING_LINE(nox::dev::net::log_id::DevNet, u8"実行順のグラフが応答に入りきらないので、残りの{0}行を捨てました", dropped_line_count);
		}
		response.SetGraphText(text);
	};
}

auto nox::dev::editor_remote::GetRemoteInstanceSnapshotQuery::GetExecuteHandler()noexcept -> Handler
{
	return [](const nox::dev::editor_remote::EditorRemoteServer& server, nox::dev::editor_remote::RemoteInstanceSnapshotResponse& response)
	{
		std::u8string text;
		text.reserve(3072);
		std::array<char, 512> line{};
		server.CollectRemoteInstances([&](nox::int64 instance_id, const nox::Object& object)
			{
				const nox::reflection::ClassInfo* const class_info = nox::reflection::FindClassInfo(object.GetType());
				const std::u8string_view full_name = class_info != nullptr ? class_info->GetFullName() : std::u8string_view(u8"Unknown");
				const std::u8string_view name = class_info != nullptr ? class_info->GetName() : std::u8string_view(u8"Unknown");
				const int length = std::snprintf(
					line.data(),
					line.size(),
					"INSTANCE|%lld|%.*s|%.*s|Active\n",
					static_cast<long long>(instance_id),
					static_cast<int>(full_name.size()),
					reinterpret_cast<const char*>(full_name.data()),
					static_cast<int>(name.size()),
					reinterpret_cast<const char*>(name.data()));
				if (text.size() + static_cast<std::size_t>(std::max(length, 0)) < 3000)
				{
					AppendAscii(text, line.data(), length);
				}
			});

		response.SetSnapshotText(text);
	};
}

auto nox::dev::editor_remote::GetMemoryProfilerSnapshotQuery::GetExecuteHandler()noexcept -> Handler
{
	return [](nox::dev::editor_remote::MemoryProfilerSnapshotResponse& response)
	{
		std::u8string allocation_text;
		allocation_text.reserve(3072);
		std::array<char, 512> line{};
		nox::uint32 allocation_count = 0;
		nox::uint32 total_size = 0;
		nox::uint32 truncated_count = 0;
		const bool profile_enabled = nox::memory::profile::EnabledMemoryProfile();

		nox::memory::CollectHeapInfoList([&](const nox::memory::HeapInfo& heap_info)
			{
				++allocation_count;
				total_size += heap_info.size;

				std::size_t first_stack_address = 0;
				if (profile_enabled && heap_info.profile_handle != 0)
				{
					const nox::memory::profile::ProfileData& profile_data = nox::memory::profile::FindProfileData(heap_info.profile_handle);
					for (const std::size_t address : profile_data.call_stack_address_table)
					{
						if (address != 0)
						{
							first_stack_address = address;
							break;
						}
					}
				}

				const int length = std::snprintf(
					line.data(),
					line.size(),
					"ALLOC|%u|%u|%u|%s|%s|0x%zx\n",
					static_cast<unsigned>(heap_info.profile_handle),
					static_cast<unsigned>(heap_info.size),
					static_cast<unsigned>(heap_info.align_size),
					ToAscii(heap_info.instance_type),
					ToAscii(heap_info.segment_type),
					first_stack_address);
				if (allocation_text.size() + static_cast<std::size_t>(std::max(length, 0)) < 2800)
				{
					AppendAscii(allocation_text, line.data(), length);
				}
				else
				{
					++truncated_count;
				}
			});

		std::u8string text;
		text.reserve(3072);
		const int summary_length = std::snprintf(
			line.data(),
			line.size(),
			"SUMMARY|%u|%u|%u|%u\n",
			profile_enabled ? 1U : 0U,
			static_cast<unsigned>(allocation_count),
			static_cast<unsigned>(total_size),
			static_cast<unsigned>(truncated_count));
		AppendAscii(text, line.data(), summary_length);
		text += allocation_text;

		response.SetSnapshotText(text);
	};
}

auto nox::dev::editor_remote::EndSyncQuery::GetExecuteHandler()noexcept -> Handler
{
	return []()
	{
	};
}

#endif // NOX_DEVELOP
