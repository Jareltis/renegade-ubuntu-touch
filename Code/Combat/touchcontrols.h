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

// ubuntu-touch: touchscreen controls for phones.
//
// Fingers become the keyboard and mouse input the game already understands (fed into DirectInput,
// see directinput.cpp), so every menu and every in-game control works without game changes:
//
//   menus, dialogs, purchase terminals (no shooter mode):
//     tap / drag            left mouse button at the finger (buttons, lists, sliders)
//     two-finger drag       mouse wheel (scrolls lists)
//
//   in the game (shooter mode):
//     left part of the screen   a floating stick appears under the thumb: move / strafe
//                               (W A S D or what they are bound to); a small push walks
//     right part of the screen  drag to look around (mouse motion)
//     buttons on the right      FIRE (held; drag on it to aim while firing), ALT (secondary fire /
//                               scope), JUMP, CROUCH (toggle), RELOAD, USE (enter vehicles, terminals,
//                               doors), weapon next / previous; along the top: MENU, mission
//                               objectives, map, first/third person, scope zoom
//   A button presses the key the game has bound to its function (Input::Get_Primary_Key_For_Function),
//   so changed key bindings carry over.
//
// Enabled with GGC_TOUCH_CONTROLS=1 (the phone launcher sets it). While enabled, SDL's own touch-to-
// mouse emulation is off so input is not doubled.
//
// Look speed: GGC_TOUCH_LOOK_SPEED=<factor> (default 1.0), multiplied with the game's own mouse
// sensitivity and the player's setting below.
//
// The player's settings (Options -> Touch Controls, dlgtouchoptions.cpp): look speed, button size,
// button opacity, left-handed layout (stick on the right, thumb buttons on the left). Kept in the
// game's registry under Software\Westwood\Renegade\Touch.
//
// Testing without a finger on the glass (same format as the Generals port's tools/touchgen.py):
//   GGC_TOUCH_SCRIPT=file   replays "<ms> down|move|up <finger> <x> <y>" lines (x, y: 0..1 of the window)
//   GGC_TOUCH_LIVE=file     takes such lines appended while the game runs (times relative to reading),
//                           plus "shot <absolute path.tga>" (screenshot of the next frame),
//                           "key <name|dik> [ms]" (press a key, default 120 ms) and "log <text>"
//   GGC_TOUCH_DEBUG=1       logs the gestures and what they emit

#pragma once

union SDL_Event;

namespace TouchControls
{
	bool Is_Enabled();

	/// From the SDL event watch (DirectInput), for SDL_EVENT_FINGER_* events.
	void Handle_Event(const SDL_Event &event);

	/// Once per frame before DirectInput reads its pending state: scripted input, timers, releases.
	void Update();

	/// The window left the front (another app, the lock screen): fingers lifted there never come
	/// back as finger-up events, so everything held is let go (toggles such as crouch included).
	void Focus_Lost();

	/// Draws the on-screen controls (shooter mode only). Between WW3D::Begin_Render and End_Render.
	void Render();

	/// The player's settings, slider positions 0..100.
	struct Settings
	{
		int LookSpeed;    ///< 50 = normal; every 25 doubles or halves the speed
		int ButtonSize;   ///< 50 = normal; 0 = 70 %, 100 = 130 %
		int Opacity;      ///< 100 = normal; 0 = a quarter
		bool LeftHanded;  ///< stick on the right, thumb buttons on the left
	};
	Settings Default_Settings();
	Settings Get_Settings();
	/// Takes effect at once; Save_Settings keeps them.
	void Set_Settings(const Settings &settings);
	void Save_Settings();

	/// GGC_TOUCH_LIVE test feed: a line that is not a touch, key, shot or log line goes to this hook
	/// first (true = handled). ggcphone.cpp: "perf <30|60> <auto|boost|max>".
	void Set_Live_Command_Hook(bool (*hook)(const char *line));
}
