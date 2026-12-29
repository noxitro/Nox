//	Copyright (c) 2023-2026 noxitro
//	SPDX-License-Identifier: MIT

///	@file	codegen_preamble.h
///	@brief	.g.cppでインクルードするヘッダ
///	@details	Query::OnExecute() の引数に書いたServiceのヘッダもここへ足す (.g.cppでQueryを実体化するため)
#pragma once
#include	"../socket_stream_writer.h"
#include	"../socket_stream_reader.h"
#include	"../editor_remote_server.h"
#include	"../../scene_manager.h"
#include	"../../scene_view.h"