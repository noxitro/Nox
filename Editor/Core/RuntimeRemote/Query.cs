// Copyright (c) 2023-2026 noxitro
// SPDX-License-Identifier: MIT

namespace Core.RuntimeRemote;

	public abstract class Query : Core.RuntimeRemote.Entity
	{
		public virtual Core.RuntimeRemote.Response? Execute() => null;
	}
