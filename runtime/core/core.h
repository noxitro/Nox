//	Copyright (c) 2023-2026 noxitro
//	SPDX-License-Identifier: MIT

///	@file	core.h
///	@brief	core
#pragma once

#include	"entry_point.h"

#include	"scene_view.h"
#include	"scene_manager.h"
#include	"engine_module.h"
#include	"core_module.h"
#include	"asset_manager.h"
#include	"asset.h"
#include	"asset_format.h"
#include	"asset_ref.h"
#include	"component_lookup.h"
#include	"component_type.h"
#include	"entity_commands.h"
#include	"entity_logic.h"
#include	"entity_system.h"
#include	"garbage_collector.h"
#include	"local_transform.h"
#include	"log_id.h"
#include	"node_descriptor.h"
#include	"service.h"
#include	"world.h"
#include	"world_registery.h"

//	editor_remote
#include	"dev/remote/remote_system.g.h"
#include	"dev/remote/remote_log.g.h"
#include	"dev/socket_stream_writer.h"
#include	"dev/socket_stream_reader.h"
#include	"dev/editor_remote_server.h"
#include	"dev/net/socket_scheduler.h"
//	SocketSchedulerのリフレクション生成コードが、引数の型の定義を要求する (Masterでも)
#include	"dev/net/server.h"
#include	"dev/net/client.h"
//	end editor_remote