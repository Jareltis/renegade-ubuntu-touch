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

// ubuntu-touch: the phone's own on-screen keyboard for the game's text fields (taken over from the
// Generals port, with the game side written for the WWUI dialogs).
//
// Lomiri offers an ordinary Wayland client no text input protocol, so SDL_StartTextInput() cannot bring
// a keyboard up there. Qt applications get theirs from the Maliit input method server over a private
// D-Bus connection; this is a small client of that server:
//
//   - the keyboard comes up when the player taps a text field (LAN nickname, save name, ...), and when
//     the touch controls open the multiplayer chat line; a dialog that merely puts the focus into a
//     field when it opens does not raise it;
//   - it goes away on a tap anywhere else, when the field loses the focus, when Enter leaves text in
//     the field, when the player closes it, and when the game goes to the background;
//   - while it covers the field that is being typed into, the picture is moved up far enough to show
//     the field above it (GgcPresentRotation::SetShift).
//
// Without a Maliit server (desktops) all of this stays inactive and costs nothing.
//
//   MALIIT_SERVER_ADDRESS        D-Bus address of the server (default: unix:path=$XDG_RUNTIME_DIR/maliit-server)
//   GGC_SCREEN_KEYBOARD=0        never use it
//   GGC_SCREEN_KEYBOARD_DEBUG=1  log the conversation with the server

#pragma once

namespace ScreenKeyboard
{
	/// Once per frame (main thread): talk to the server, type what arrived into the field, drop the
	/// keyboard when its field is gone, keep the picture shift up to date.
	void Update();

	/// A tap at this point of the screen (game pixels). On a text field it asks for the keyboard,
	/// anywhere else it sends the keyboard away.
	void On_Tap(float x, float y);

	/// Bring the keyboard up for the next text field that takes the focus within a moment (the chat
	/// line the game opens for a key press).
	void Show_For_Next_Field();

	/// The keyboard is up (asked for and not sent away since).
	bool Is_Shown();

	/// Close the connection (shutdown).
	void Shutdown();
}
