//	Copyright (c) 2023-2026 noxitro
//	SPDX-License-Identifier: MIT

#include	"pch.h"
#if NOX_DEVELOP
#include	"remote_log.g.h"

auto nox::dev::editor_remote::SendLog::GetExecuteHandler()noexcept -> Handler
{
	return []()
	{
	};
}
#endif // NOX_DEVELOP
