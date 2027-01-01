//	Copyright (c) 2023-2026 noxitro
//	SPDX-License-Identifier: MIT

///	@file	stream_reader.cpp
///	@brief	stream_reader
#include	"pch.h"
#include	"stream_reader.h"

#include	"../io/file.h"
#include	"../assertion.h"
#include	<span>

nox::io::FileStreamReader::FileStreamReader(std::u8string_view path) :
	ifs_(reinterpret_cast<const char*>(path.data()), std::ios::binary)
{
	NOX_ASSERT(ifs_.is_open(), u8"failed to open file: {0}", path);
}

void nox::io::FileStreamReader::Read(std::span<std::byte> dest)
{
	ifs_.read(reinterpret_cast<nox::char8*>(dest.data()), static_cast<std::streamsize>(dest.size()));
}

void nox::io::SpanStreamReader::Read(std::span<std::byte> dest)
{
	NOX_ASSERT(position_ <= buffer_.size(), u8"position_ is out of buffer range");
	NOX_ASSERT(dest.size() <= buffer_.size() - position_, u8"dest size is too large for remaining buffer");
	std::copy_n(buffer_.begin() + position_, dest.size(), dest.begin());
	position_ += static_cast<nox::uint32>(dest.size());
}

nox::io::FileSpanStreamReader::FileSpanStreamReader(const std::u8string_view path)
{
	[[maybe_unused]] const bool is_opened = file_.Open(path, u8"rb");
	NOX_ASSERT(is_opened, u8"failed to open file: {0}", path);
}

void nox::io::FileSpanStreamReader::Read(std::span<std::byte> dest)
{
	NOX_ASSERT(file_.IsOpen(), u8"file is not open");
	auto read_span = file_.Read(dest);
	NOX_ASSERT(read_span.size() == dest.size(), u8"failed to read the requested number of bytes");
}
