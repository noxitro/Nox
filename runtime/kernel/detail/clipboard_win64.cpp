//	Copyright (c) 2023-2026 noxitro
//	SPDX-License-Identifier: MIT

///	@file	clipboard_win64.cpp
///	@brief	clipboard_win64
#include	"pch.h"
#include	"clipboard_win64.h"

#if NOX_WIN64
#include	"log_trace.h"
#include	"assertion.h"
#include	"string_format.h"
#include	"../log_id.h"

#include	"../win64_socket.h"

bool nox::clipboard::Clear()
{
	if (::OpenClipboard(nullptr) == FALSE)
	{
		NOX_ERROR_LINE(nox::log_id::kOS, u8"OpenClipboard failed.");
		return false;
	}

	if (::EmptyClipboard() == FALSE)
	{
		NOX_ERROR_LINE(nox::log_id::kOS, u8"EmptyClipboard failed.");
		return false;
	}

	if (::CloseClipboard() == FALSE)
	{
		NOX_ERROR_LINE(nox::log_id::kOS, u8"CloseClipboard failed.");
		return false;
	}
	return true;
}

bool nox::clipboard::SetText(const std::u8string_view text)
{
	if (::OpenClipboard(nullptr) == FALSE)
	{
		return false;
	}

	if (::EmptyClipboard() == FALSE)
	{
		NOX_ERROR_LINE(nox::log_id::kOS, u8"EmptyClipboard failed.");
		return false;
	}

	::HGLOBAL handle_mem = ::GlobalAlloc(GMEM_MOVEABLE, text.size() + 1);
	if (handle_mem == nullptr)
	{
		NOX_ERROR_LINE(nox::log_id::kOS, u8"GlobalAlloc failed.");
		if (::CloseClipboard() == FALSE)
		{
			NOX_ERROR_LINE(nox::log_id::kOS, u8"CloseClipboard failed.");
			return false;
		}
		return false;
	}

	::PSTR str_ptr = static_cast<::PSTR>(::GlobalLock(handle_mem));

	const ::errno_t error = ::memcpy_s(str_ptr, (text.size() + 1) , text.data(), text.size() );
	if (error != 0)
	{
		NOX_ERROR_LINE(nox::log_id::kOS, u8"memcpy_s failed.");
		::GlobalUnlock(handle_mem);
		::GlobalFree(handle_mem);
		if (::CloseClipboard() == FALSE)
		{
			NOX_ERROR_LINE(nox::log_id::kOS, u8"CloseClipboard failed.");
			return false;
		}
		return false;
	}

	::GlobalUnlock(handle_mem);
	::SetClipboardData(CF_TEXT, handle_mem);
	::GlobalFree(handle_mem);
	if (::CloseClipboard() == FALSE)
	{
		NOX_ERROR_LINE(nox::log_id::kOS, u8"CloseClipboard failed.");
		return false;
	}
	return true;
}

std::optional<nox::U16String> nox::clipboard::GetText()
{
	return std::nullopt;
}

std::optional<nox::U16StringView> nox::clipboard::GetText(std::span<nox::char16> dest_buffer)
{
	if (::OpenClipboard(nullptr) == FALSE)
	{
		NOX_ERROR_LINE(nox::log_id::kOS, u8"OpenClipboard failed.");
		return std::nullopt;
	}

	return std::nullopt;
}
#endif // NOX_WIN64
