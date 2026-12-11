/*
**	Command & Conquer Renegade(tm)
**	Copyright 2026 The Renegade Ubuntu Touch port contributors
**
**	This program is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**
**	This program is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

// ubuntu-touch: the game channel list of the LAN lobby keeps a reference to a Westwood Online channel
// next to each game. Without Westwood Online (a COM interface that only exists on Windows, and a
// service that closed long ago) there never is one: the LAN code only passes empty references around,
// so the type just has to be complete.

#pragma once

#include "renegade_build_config.h"

#if RENEGADE_WITH_LEGACY_WOL

#include <WWOnline/WOLChannel.h>

#else

#include "WWOnline/RefCounted.h"
#include "WWOnline/RefPtr.h"

namespace WOL
{
struct Channel;
}

namespace WWOnline
{
class ChannelData : public RefCounted
{
public:
	WOL::Channel &GetData(void);	// not defined: nothing calls it without Westwood Online
};
}

#endif
