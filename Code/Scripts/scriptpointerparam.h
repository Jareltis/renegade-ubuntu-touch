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

// ubuntu-touch: a pointer through a custom event's int parameter.
//
// The script API hands a custom event's parameter over as an int. A few scripts sent the address of one
// of their local variables through it (a question the receiver answers at once, e.g. "which area is
// active?"), casting the pointer to int and back. On a 64-bit build the pointer lost its upper half and
// the receiver wrote through a wrong address: the fourth campaign mission (M03.mix) crashed as soon as a
// soldier was hit. The pointer now goes into a small table, and the parameter carries its slot. Only for
// events delivered at once (Send_Custom_Event without a delay, as all of these are): a slot is reused
// after 256 more pointers.

#pragma once

namespace ScriptPointerParam
{
	const int kSlots = 256;
	const int kTag = 0x7C5E0000;	// a parameter made here: kTag | slot

	inline void *&Slot(int index)
	{
		static void *slots[kSlots];
		return slots[index & (kSlots - 1)];
	}

	// the parameter to send for this pointer
	inline int Encode(void *pointer)
	{
		static unsigned int next = 0;
		const int index = static_cast<int>(next++ & (kSlots - 1));
		Slot(index) = pointer;
		return kTag | index;
	}

	// the pointer a parameter made by Encode stands for; NULL for any other parameter
	template <typename T>
	inline T *Decode(int param)
	{
		if ((param & ~(kSlots - 1)) != kTag) {
			return 0;
		}
		return static_cast<T *>(Slot(param & (kSlots - 1)));
	}
}
