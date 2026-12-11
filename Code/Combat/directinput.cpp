/*
**	Command & Conquer Renegade(tm)
**	Copyright 2025 Electronic Arts Inc.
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

/***********************************************************************************************
 ***                            Confidential - Westwood Studios                              ***
 ***********************************************************************************************
 *                                                                                             *
 *                 Project Name : Commando                                                     *
 *                                                                                             *
 *                     $Archive:: /Commando/Code/Combat/directinput.cpp                       $*
 *                                                                                             *
 *                      $Author:: Patrick                                                     $*
 *                                                                                             *
 *                     $Modtime:: 1/15/02 5:32p                                               $*
 *                                                                                             *
 *                    $Revision:: 25                                                         $*
 *                                                                                             *
 *---------------------------------------------------------------------------------------------*
 * Functions:                                                                                  *
 * - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */

#include "directinput.h"

#include "debug.h"
#include "dinput.h"
#include "input.h"
#include "timemgr.h"
#include "win.h"

#include <SDL3/SDL.h>

#include "ww3d2/presentrotation.h"
#include "touchcontrols.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <mutex>

namespace {

struct KeyboardMapping {
	int DIk;
	SDL_Scancode Scancode;
};

#define MAP_KEY(dik, scancode) { dik, SDL_SCANCODE_##scancode }

static const KeyboardMapping KeyboardMappings[] = {
	MAP_KEY(DIK_ESCAPE, ESCAPE),
	MAP_KEY(DIK_1, 1),
	MAP_KEY(DIK_2, 2),
	MAP_KEY(DIK_3, 3),
	MAP_KEY(DIK_4, 4),
	MAP_KEY(DIK_5, 5),
	MAP_KEY(DIK_6, 6),
	MAP_KEY(DIK_7, 7),
	MAP_KEY(DIK_8, 8),
	MAP_KEY(DIK_9, 9),
	MAP_KEY(DIK_0, 0),
	MAP_KEY(DIK_MINUS, MINUS),
	MAP_KEY(DIK_EQUALS, EQUALS),
	MAP_KEY(DIK_BACK, BACKSPACE),
	MAP_KEY(DIK_TAB, TAB),
	MAP_KEY(DIK_Q, Q),
	MAP_KEY(DIK_W, W),
	MAP_KEY(DIK_E, E),
	MAP_KEY(DIK_R, R),
	MAP_KEY(DIK_T, T),
	MAP_KEY(DIK_Y, Y),
	MAP_KEY(DIK_U, U),
	MAP_KEY(DIK_I, I),
	MAP_KEY(DIK_O, O),
	MAP_KEY(DIK_P, P),
	MAP_KEY(DIK_LBRACKET, LEFTBRACKET),
	MAP_KEY(DIK_RBRACKET, RIGHTBRACKET),
	MAP_KEY(DIK_RETURN, RETURN),
	MAP_KEY(DIK_LCONTROL, LCTRL),
	MAP_KEY(DIK_A, A),
	MAP_KEY(DIK_S, S),
	MAP_KEY(DIK_D, D),
	MAP_KEY(DIK_F, F),
	MAP_KEY(DIK_G, G),
	MAP_KEY(DIK_H, H),
	MAP_KEY(DIK_J, J),
	MAP_KEY(DIK_K, K),
	MAP_KEY(DIK_L, L),
	MAP_KEY(DIK_SEMICOLON, SEMICOLON),
	MAP_KEY(DIK_APOSTROPHE, APOSTROPHE),
	MAP_KEY(DIK_GRAVE, GRAVE),
	MAP_KEY(DIK_LSHIFT, LSHIFT),
	MAP_KEY(DIK_BACKSLASH, BACKSLASH),
	MAP_KEY(DIK_Z, Z),
	MAP_KEY(DIK_X, X),
	MAP_KEY(DIK_C, C),
	MAP_KEY(DIK_V, V),
	MAP_KEY(DIK_B, B),
	MAP_KEY(DIK_N, N),
	MAP_KEY(DIK_M, M),
	MAP_KEY(DIK_COMMA, COMMA),
	MAP_KEY(DIK_PERIOD, PERIOD),
	MAP_KEY(DIK_SLASH, SLASH),
	MAP_KEY(DIK_RSHIFT, RSHIFT),
	MAP_KEY(DIK_MULTIPLY, KP_MULTIPLY),
	MAP_KEY(DIK_LALT, LALT),
	MAP_KEY(DIK_SPACE, SPACE),
	MAP_KEY(DIK_CAPITAL, CAPSLOCK),
	MAP_KEY(DIK_F1, F1),
	MAP_KEY(DIK_F2, F2),
	MAP_KEY(DIK_F3, F3),
	MAP_KEY(DIK_F4, F4),
	MAP_KEY(DIK_F5, F5),
	MAP_KEY(DIK_F6, F6),
	MAP_KEY(DIK_F7, F7),
	MAP_KEY(DIK_F8, F8),
	MAP_KEY(DIK_F9, F9),
	MAP_KEY(DIK_F10, F10),
	MAP_KEY(DIK_NUMLOCK, NUMLOCKCLEAR),
	MAP_KEY(DIK_SCROLL, SCROLLLOCK),
	MAP_KEY(DIK_NUMPAD7, KP_7),
	MAP_KEY(DIK_NUMPAD8, KP_8),
	MAP_KEY(DIK_NUMPAD9, KP_9),
	MAP_KEY(DIK_SUBTRACT, KP_MINUS),
	MAP_KEY(DIK_NUMPAD4, KP_4),
	MAP_KEY(DIK_NUMPAD5, KP_5),
	MAP_KEY(DIK_NUMPAD6, KP_6),
	MAP_KEY(DIK_ADD, KP_PLUS),
	MAP_KEY(DIK_NUMPAD1, KP_1),
	MAP_KEY(DIK_NUMPAD2, KP_2),
	MAP_KEY(DIK_NUMPAD3, KP_3),
	MAP_KEY(DIK_NUMPAD0, KP_0),
	MAP_KEY(DIK_DECIMAL, KP_PERIOD),
	MAP_KEY(DIK_F11, F11),
	MAP_KEY(DIK_F12, F12),
	MAP_KEY(DIK_F13, F13),
	MAP_KEY(DIK_F14, F14),
	MAP_KEY(DIK_F15, F15),
	MAP_KEY(DIK_NUMPADENTER, KP_ENTER),
	MAP_KEY(DIK_RCONTROL, RCTRL),
	MAP_KEY(DIK_DIVIDE, KP_DIVIDE),
	MAP_KEY(DIK_SYSRQ, PRINTSCREEN),
	MAP_KEY(DIK_RALT, RALT),
	MAP_KEY(DIK_HOME, HOME),
	MAP_KEY(DIK_UP, UP),
	MAP_KEY(DIK_PRIOR, PAGEUP),
	MAP_KEY(DIK_LEFT, LEFT),
	MAP_KEY(DIK_RIGHT, RIGHT),
	MAP_KEY(DIK_END, END),
	MAP_KEY(DIK_DOWN, DOWN),
	MAP_KEY(DIK_NEXT, PAGEDOWN),
	MAP_KEY(DIK_INSERT, INSERT),
	MAP_KEY(DIK_DELETE, DELETE),
	MAP_KEY(DIK_LWIN, LGUI),
	MAP_KEY(DIK_RWIN, RGUI),
	MAP_KEY(DIK_APPS, APPLICATION),
};

#undef MAP_KEY

// ubuntu-touch: recursive. SDL calls the event watch again from inside calls made with the lock held:
// leaving the relative mouse mode on focus loss (Handle_Focus_Change) makes SDL's Wayland backend warp
// the cursor back, which it emulates with a mouse motion event, delivered at once to this event watch.
// With a plain mutex the main thread waited for itself for good (a desktop window that lost the focus
// during a mission froze).
std::recursive_mutex InputMutex;
bool KeyboardHeld[DirectInput::NUM_KEYBOARD_BUTTONS] = {};
bool KeyboardPressed[DirectInput::NUM_KEYBOARD_BUTTONS] = {};
bool KeyboardReleased[DirectInput::NUM_KEYBOARD_BUTTONS] = {};
bool MouseHeld[DirectInput::NUM_MOUSE_BUTTONS] = {};
bool MousePressed[DirectInput::NUM_MOUSE_BUTTONS] = {};
bool MouseReleased[DirectInput::NUM_MOUSE_BUTTONS] = {};
bool JoystickHeld[DirectInput::NUM_JOYSTICK_BUTTONS] = {};
int32_t PendingMouseAxis[DirectInput::NUM_MOUSE_AXIS] = {};
Vector3 PendingCursorPos(0.0f, 0.0f, 0.0f);
int PendingLastKeyPressed = 0;
SDL_Gamepad *ActiveGamepad = NULL;
bool EventWatchInstalled = false;
bool InputAcquiredState = false;
bool CapturedState = false;
bool InputFocusState = false;

constexpr char BUTTON_BIT_DOUBLE = 8;
constexpr float BUTTON_DOUBLE_THRESHHOLD = 0.25f;

char Build_Button_State(bool held, bool hit, bool released)
{
	char state = 0;
	if (held) {
		state |= DirectInput::DI_BUTTON_HELD;
	}
	if (hit) {
		state |= DirectInput::DI_BUTTON_HIT;
	}
	if (released) {
		state |= DirectInput::DI_BUTTON_RELEASED;
	}
	return state;
}

int SDL_Mouse_Button_To_Index(Uint8 button)
{
	switch (button) {
		case SDL_BUTTON_LEFT:
			return 0;
		case SDL_BUTTON_RIGHT:
			return 1;
		case SDL_BUTTON_MIDDLE:
			return 2;
		default:
			return -1;
	}
}

int SDL_To_DIK(SDL_Scancode scancode)
{
	for (const KeyboardMapping &mapping : KeyboardMappings) {
		if (mapping.Scancode == scancode) {
			return mapping.DIk;
		}
	}

	return 0;
}

void Flush_Locked()
{
	std::memset(KeyboardHeld, 0, sizeof(KeyboardHeld));
	std::memset(KeyboardPressed, 0, sizeof(KeyboardPressed));
	std::memset(KeyboardReleased, 0, sizeof(KeyboardReleased));
	std::memset(MouseHeld, 0, sizeof(MouseHeld));
	std::memset(MousePressed, 0, sizeof(MousePressed));
	std::memset(MouseReleased, 0, sizeof(MouseReleased));
	std::memset(JoystickHeld, 0, sizeof(JoystickHeld));
	std::memset(PendingMouseAxis, 0, sizeof(PendingMouseAxis));
	PendingCursorPos.Set(0.0f, 0.0f, 0.0f);
	PendingLastKeyPressed = 0;
}

void Close_Gamepad()
{
	if (ActiveGamepad != NULL) {
		SDL_CloseGamepad(ActiveGamepad);
		ActiveGamepad = NULL;
	}
}

void Ensure_Gamepad()
{
	if (ActiveGamepad != NULL && SDL_GamepadConnected(ActiveGamepad)) {
		return;
	}

	Close_Gamepad();

	int gamepad_count = 0;
	SDL_JoystickID *gamepads = SDL_GetGamepads(&gamepad_count);
	if (gamepads != NULL && gamepad_count > 0) {
		ActiveGamepad = SDL_OpenGamepad(gamepads[0]);
	}
	SDL_free(gamepads);
}

SDL_Window *Get_Input_Window()
{
	SDL_Window *window = SDL_GetKeyboardFocus();
	if (window == NULL) {
		window = SDL_GetMouseFocus();
	}
	return window;
}

SDL_Window *Get_Capture_Window(SDL_Window *preferred_window = NULL)
{
	if (preferred_window != NULL) {
		return preferred_window;
	}

	SDL_Window *window = Get_Input_Window();
	if (window != NULL) {
		return window;
	}

	return reinterpret_cast<SDL_Window *>(MainWindow);
}

void Convert_Window_Coordinates_To_Render(float x, float y, float &render_x, float &render_y)
{
	render_x = x;
	render_y = y;

	SDL_Window *window = Get_Input_Window();
	if (window == NULL) {
		return;
	}

	int window_width = 0;
	int window_height = 0;
	if (!SDL_GetWindowSize(window, &window_width, &window_height) || window_width <= 0 || window_height <= 0) {
		return;
	}

	int pixel_width = 0;
	int pixel_height = 0;
	if (!SDL_GetWindowSizeInPixels(window, &pixel_width, &pixel_height) || pixel_width <= 0 || pixel_height <= 0) {
		pixel_width = window_width;
		pixel_height = window_height;
	}

	render_x = x * static_cast<float>(pixel_width) / static_cast<float>(window_width);
	render_y = y * static_cast<float>(pixel_height) / static_cast<float>(window_height);

	// ubuntu-touch: window pixels -> the logical (rotated / scaled) picture the game draws.
	if (GgcPresentRotation::Active()) {
		const float physical_x = render_x;
		const float physical_y = render_y;
		GgcPresentRotation::ToLogical(physical_x, physical_y, static_cast<float>(pixel_width), static_cast<float>(pixel_height), render_x, render_y);
	}
}

void Convert_Render_Coordinates_To_Window(float x, float y, float &window_x, float &window_y)
{
	window_x = x;
	window_y = y;

	SDL_Window *window = Get_Input_Window();
	if (window == NULL) {
		return;
	}

	int window_width = 0;
	int window_height = 0;
	if (!SDL_GetWindowSize(window, &window_width, &window_height) || window_width <= 0 || window_height <= 0) {
		return;
	}

	int pixel_width = 0;
	int pixel_height = 0;
	if (!SDL_GetWindowSizeInPixels(window, &pixel_width, &pixel_height) || pixel_width <= 0 || pixel_height <= 0) {
		pixel_width = window_width;
		pixel_height = window_height;
	}

	// ubuntu-touch: logical picture -> window pixels, the inverse of the mapping above.
	if (GgcPresentRotation::Active()) {
		const float logical_x = x;
		const float logical_y = y;
		GgcPresentRotation::ToPhysical(logical_x, logical_y, static_cast<float>(pixel_width), static_cast<float>(pixel_height), x, y);
	}

	window_x = x * static_cast<float>(window_width) / static_cast<float>(pixel_width);
	window_y = y * static_cast<float>(window_height) / static_cast<float>(pixel_height);
}

void Set_Pending_Cursor_Position(float x, float y)
{
	Convert_Window_Coordinates_To_Render(x, y, PendingCursorPos.X, PendingCursorPos.Y);
}

void Restore_Cursor_Position(SDL_Window *window)
{
	if (window == NULL) {
		return;
	}

	Vector3 cursor_pos;
	DirectInput::Get_Cursor_Pos(&cursor_pos);

	float window_x = cursor_pos.X;
	float window_y = cursor_pos.Y;
	Convert_Render_Coordinates_To_Window(cursor_pos.X, cursor_pos.Y, window_x, window_y);
	SDL_WarpMouseInWindow(window, window_x, window_y);
}

void Set_Relative_Mouse_Mode(SDL_Window *window, bool enabled)
{
	if (window == NULL) {
		return;
	}

	if (SDL_GetWindowRelativeMouseMode(window) == enabled) {
		return;
	}

	SDL_SetWindowRelativeMouseMode(window, enabled);
	if (!enabled) {
		Restore_Cursor_Position(window);
	}
}

void Update_Capture_Mode(void)
{
	SDL_Window *window = Get_Capture_Window();
	const bool shooter_mode = Input::Is_Shooter_Mode_Enabled();
	if (CapturedState == shooter_mode) {
		Set_Relative_Mouse_Mode(window, shooter_mode);
		return;
	}

	Vector3 cursor_pos;
	DirectInput::Get_Cursor_Pos(&cursor_pos);
	if (SDL_getenv("GGC_TOUCH_DEBUG") != NULL) {
		std::fprintf(stderr, "[touch] capture mode %d -> %d: input flushed\n", CapturedState ? 1 : 0, shooter_mode ? 1 : 0);
	}
	DirectInput::Flush();
	DirectInput::Reset_Cursor_Pos(Vector2(cursor_pos.X, cursor_pos.Y));

	CapturedState = shooter_mode;
	Set_Relative_Mouse_Mode(window, shooter_mode);
}

bool SDLCALL DirectInput_Event_Watch(void *, SDL_Event *event)
{
	// ubuntu-touch: fingers go to the touch controls, which feed keys and mouse back in through the
	// Touch_* functions below (they take the lock themselves).
	if (event->type == SDL_EVENT_FINGER_DOWN || event->type == SDL_EVENT_FINGER_MOTION
		|| event->type == SDL_EVENT_FINGER_UP || event->type == SDL_EVENT_FINGER_CANCELED) {
		TouchControls::Handle_Event(*event);
		return true;
	}
	// ubuntu-touch: a finger lifted while another app or the lock screen is in front never comes
	// back as a finger-up event: the touch controls let go of everything when the window loses focus.
	if (event->type == SDL_EVENT_WINDOW_FOCUS_LOST || event->type == SDL_EVENT_WILL_ENTER_BACKGROUND
		|| event->type == SDL_EVENT_DID_ENTER_BACKGROUND) {
		TouchControls::Focus_Lost();
	}
	if (TouchControls::Is_Enabled()
		&& (event->type == SDL_EVENT_WINDOW_FOCUS_LOST || event->type == SDL_EVENT_WINDOW_FOCUS_GAINED)) {
		std::fprintf(stderr, "[ggc] %llu ms: keyboard focus %s\n", static_cast<unsigned long long>(SDL_GetTicks()),
			event->type == SDL_EVENT_WINDOW_FOCUS_GAINED ? "gained" : "lost");
	}

	std::lock_guard<std::recursive_mutex> lock(InputMutex);

	switch (event->type) {
		case SDL_EVENT_WILL_ENTER_FOREGROUND:
		case SDL_EVENT_DID_ENTER_FOREGROUND:
		case SDL_EVENT_WINDOW_FOCUS_GAINED:
			DirectInput::Handle_Focus_Change(true);
			GameInFocus = true;
			break;

		case SDL_EVENT_WILL_ENTER_BACKGROUND:
		case SDL_EVENT_DID_ENTER_BACKGROUND:
		case SDL_EVENT_WINDOW_FOCUS_LOST:
			DirectInput::Handle_Focus_Change(false);
			break;

		case SDL_EVENT_KEY_DOWN:
			if (!InputAcquiredState || event->key.repeat) {
				break;
			}
			if (const int dik = SDL_To_DIK(event->key.scancode); dik > 0 && dik < DirectInput::NUM_KEYBOARD_BUTTONS) {
				if (!KeyboardHeld[dik]) {
					KeyboardPressed[dik] = true;
				}
				KeyboardHeld[dik] = true;
				PendingLastKeyPressed = dik;
			}
			break;

		case SDL_EVENT_KEY_UP:
			if (!InputAcquiredState) {
				break;
			}
			if (const int dik = SDL_To_DIK(event->key.scancode); dik > 0 && dik < DirectInput::NUM_KEYBOARD_BUTTONS) {
				if (KeyboardHeld[dik]) {
					KeyboardReleased[dik] = true;
				}
				KeyboardHeld[dik] = false;
			}
			break;

		case SDL_EVENT_MOUSE_MOTION:
			if (!CapturedState) {
				Set_Pending_Cursor_Position(event->motion.x, event->motion.y);
				break;
			}
			{
				// ubuntu-touch: motion on a rotated picture turns with it.
				float delta_x = event->motion.xrel;
				float delta_y = event->motion.yrel;
				SDL_Window *motion_window = Get_Input_Window();
				int motion_width = 0;
				int motion_height = 0;
				if (GgcPresentRotation::Active() && motion_window != NULL
					&& SDL_GetWindowSize(motion_window, &motion_width, &motion_height) && motion_width > 0 && motion_height > 0) {
					GgcPresentRotation::DeltaToLogical(event->motion.xrel, event->motion.yrel,
						static_cast<float>(motion_width), static_cast<float>(motion_height), delta_x, delta_y);
				}
				PendingMouseAxis[DirectInput::MOUSE_X_AXIS] += static_cast<int32_t>(std::lround(delta_x));
				PendingMouseAxis[DirectInput::MOUSE_Y_AXIS] += static_cast<int32_t>(std::lround(delta_y));
			}
			// WWUI hit-testing/rendering uses the drawable resolution even while
			// gameplay input remains driven by relative mouse axes.
			Set_Pending_Cursor_Position(event->motion.x, event->motion.y);
			break;

		case SDL_EVENT_MOUSE_BUTTON_DOWN:
			if (!InputAcquiredState) {
				break;
			}
			if (const int index = SDL_Mouse_Button_To_Index(event->button.button); index >= 0) {
				if (!MouseHeld[index]) {
					MousePressed[index] = true;
				}
				MouseHeld[index] = true;
				Set_Pending_Cursor_Position(event->button.x, event->button.y);
			}
			break;

		case SDL_EVENT_MOUSE_BUTTON_UP:
			if (!InputAcquiredState) {
				break;
			}
			if (const int index = SDL_Mouse_Button_To_Index(event->button.button); index >= 0) {
				if (MouseHeld[index]) {
					MouseReleased[index] = true;
				}
				MouseHeld[index] = false;
				Set_Pending_Cursor_Position(event->button.x, event->button.y);
			}
			break;

		case SDL_EVENT_MOUSE_WHEEL:
			if (!InputAcquiredState) {
				break;
			}
			{
				int scroll = event->wheel.integer_y;
				if (scroll == 0) {
					scroll = static_cast<int>(std::lround(event->wheel.y));
				}
				if (event->wheel.direction == SDL_MOUSEWHEEL_FLIPPED) {
					scroll = -scroll;
				}
				PendingMouseAxis[DirectInput::MOUSE_Z_AXIS] += scroll;
			}
			break;

		default:
			break;
	}

	return true;
}

} // namespace

char	DirectInput::DIKeyboardButtons[NUM_KEYBOARD_BUTTONS];
char	DirectInput::DIMouseButtons[NUM_MOUSE_BUTTONS];
int32_t	DirectInput::DIMouseAxis[NUM_MOUSE_AXIS];
char	DirectInput::DIJoystickButtons[NUM_JOYSTICK_BUTTONS];
int32_t	DirectInput::DIJoystickAxis[2];
float	DirectInput::ButtonLastHitTime[NUM_KEYBOARD_BUTTONS];
Vector3	DirectInput::CursorPos(0, 0, 0);
bool	DirectInput::EatMouseHeld = false;
bool	DirectInput::Captured = false;
int	DirectInput::LastKeyPressed = 0;

void DirectInput::Init( void )
{
	WWDEBUG_SAY(("DirectInput: Init\n"));

	if (!EventWatchInstalled) {
		EventWatchInstalled = SDL_AddEventWatch(DirectInput_Event_Watch, NULL);
	}

	{
		std::lock_guard<std::recursive_mutex> lock(InputMutex);
		Flush_Locked();
		std::memset(DIKeyboardButtons, 0, sizeof(DIKeyboardButtons));
		std::memset(DIMouseButtons, 0, sizeof(DIMouseButtons));
		std::memset(DIMouseAxis, 0, sizeof(DIMouseAxis));
		std::memset(DIJoystickButtons, 0, sizeof(DIJoystickButtons));
		std::memset(DIJoystickAxis, 0, sizeof(DIJoystickAxis));
		LastKeyPressed = 0;
		EatMouseHeld = false;
		for (int index = 0; index < NUM_KEYBOARD_BUTTONS; ++index) {
			ButtonLastHitTime[index] = 1000.0f;
		}
	}

	GameInFocus = (MainWindow != NULL);
	InputFocusState = GameInFocus;
	Acquire();
}

void DirectInput::Shutdown( void )
{
	WWDEBUG_SAY(("DirectInput: Shutdown\n"));

	Unacquire();
	Close_Gamepad();

	if (EventWatchInstalled) {
		SDL_RemoveEventWatch(DirectInput_Event_Watch, NULL);
		EventWatchInstalled = false;
	}

	Flush();
}

void DirectInput::Flush( void )
{
	std::lock_guard<std::recursive_mutex> lock(InputMutex);
	Flush_Locked();
	std::memset(DIKeyboardButtons, 0, sizeof(DIKeyboardButtons));
	std::memset(DIMouseButtons, 0, sizeof(DIMouseButtons));
	std::memset(DIMouseAxis, 0, sizeof(DIMouseAxis));
	std::memset(DIJoystickButtons, 0, sizeof(DIJoystickButtons));
	std::memset(DIJoystickAxis, 0, sizeof(DIJoystickAxis));
	LastKeyPressed = 0;
	EatMouseHeld = false;
}

void DirectInput::Acquire(void)
{
	if (Captured) {
		return;
	}

	Flush();

	float mouse_x = 0.0f;
	float mouse_y = 0.0f;
	SDL_GetMouseState(&mouse_x, &mouse_y);
	Convert_Window_Coordinates_To_Render(mouse_x, mouse_y, CursorPos.X, CursorPos.Y);
	CursorPos.Z = 0.0f;

	{
		std::lock_guard<std::recursive_mutex> lock(InputMutex);
		PendingCursorPos = CursorPos;
	}

	Captured = true;
	InputAcquiredState = true;
	CapturedState = false;
	Update_Capture_Mode();
}

void DirectInput::Unacquire(void)
{
	if (!Captured) {
		return;
	}

	Captured = false;
	InputAcquiredState = false;
	CapturedState = false;
	InputFocusState = false;
	Set_Relative_Mouse_Mode(Get_Capture_Window(), false);

	Flush();
}

void DirectInput::Handle_Focus_Change(bool focused)
{
	InputFocusState = focused;
	if (!focused) {
		InputAcquiredState = false;
		CapturedState = false;
		Set_Relative_Mouse_Mode(Get_Capture_Window(), false);
		Flush_Locked();
		return;
	}

	if (Captured) {
		InputAcquiredState = true;
		CapturedState = false;
	}
}

void DirectInput::ReadKeyboard( void )
{
	std::lock_guard<std::recursive_mutex> lock(InputMutex);

	for (int index = 0; index < NUM_KEYBOARD_BUTTONS; ++index) {
		DIKeyboardButtons[index] = Build_Button_State(KeyboardHeld[index], KeyboardPressed[index], KeyboardReleased[index]);
		KeyboardPressed[index] = false;
		KeyboardReleased[index] = false;
	}

	DIKeyboardButtons[DIK_CONTROL] = DIKeyboardButtons[DIK_LCONTROL] | DIKeyboardButtons[DIK_RCONTROL];
	DIKeyboardButtons[DIK_SHIFT] = DIKeyboardButtons[DIK_LSHIFT] | DIKeyboardButtons[DIK_RSHIFT];
	DIKeyboardButtons[DIK_ALT] = DIKeyboardButtons[DIK_LALT] | DIKeyboardButtons[DIK_RALT];
	DIKeyboardButtons[DIK_WIN] = DIKeyboardButtons[DIK_LWIN] | DIKeyboardButtons[DIK_RWIN];

	LastKeyPressed = PendingLastKeyPressed;
	PendingLastKeyPressed = 0;
}

void DirectInput::ReadMouse( void )
{
	std::lock_guard<std::recursive_mutex> lock(InputMutex);

	for (int index = 0; index < NUM_MOUSE_BUTTONS; ++index) {
		DIMouseButtons[index] = Build_Button_State(MouseHeld[index], MousePressed[index], MouseReleased[index]);
		MousePressed[index] = false;
		MouseReleased[index] = false;
	}

	for (int axis = 0; axis < NUM_MOUSE_AXIS; ++axis) {
		DIMouseAxis[axis] = PendingMouseAxis[axis];
		PendingMouseAxis[axis] = 0;
	}

	CursorPos = PendingCursorPos;

	if (EatMouseHeld) {
		DIMouseButtons[BUTTON_MOUSE_LEFT & 0xFF] &= ~DI_BUTTON_HELD;
		DIMouseButtons[BUTTON_MOUSE_LEFT & 0xFF] &= ~DI_BUTTON_HIT;
		DIMouseButtons[BUTTON_MOUSE_LEFT & 0xFF] |= DI_BUTTON_RELEASED;
	}

	if (DIMouseButtons[BUTTON_MOUSE_LEFT & 0xFF] & DI_BUTTON_RELEASED) {
		EatMouseHeld = false;
	}
}

void DirectInput::ReadJoystick( void )
{
	Ensure_Gamepad();

	bool button_a_down = false;
	bool button_b_down = false;
	int32_t axis_x = 0;
	int32_t axis_y = 0;

	if (ActiveGamepad != NULL) {
		button_a_down = SDL_GetGamepadButton(ActiveGamepad, SDL_GAMEPAD_BUTTON_SOUTH);
		button_b_down = SDL_GetGamepadButton(ActiveGamepad, SDL_GAMEPAD_BUTTON_EAST);
		axis_x = static_cast<int32_t>(std::lround((SDL_GetGamepadAxis(ActiveGamepad, SDL_GAMEPAD_AXIS_LEFTX) * 1000.0f) / 32767.0f));
		axis_y = static_cast<int32_t>(std::lround((SDL_GetGamepadAxis(ActiveGamepad, SDL_GAMEPAD_AXIS_LEFTY) * 1000.0f) / 32767.0f));
	}

	DIJoystickButtons[0] = Build_Button_State(button_a_down, button_a_down && !JoystickHeld[0], !button_a_down && JoystickHeld[0]);
	DIJoystickButtons[1] = Build_Button_State(button_b_down, button_b_down && !JoystickHeld[1], !button_b_down && JoystickHeld[1]);
	JoystickHeld[0] = button_a_down;
	JoystickHeld[1] = button_b_down;

	DIJoystickAxis[JOYSTICK_X_AXIS] = axis_x;
	DIJoystickAxis[JOYSTICK_Y_AXIS] = axis_y;
}

// ubuntu-touch: see directinput.h and touchcontrols.h.
namespace {
float TouchMotionRemainderX = 0.0f;
float TouchMotionRemainderY = 0.0f;
}

void DirectInput::Touch_Key(int dik, bool down)
{
	std::lock_guard<std::recursive_mutex> lock(InputMutex);
	if (dik <= 0 || dik >= NUM_KEYBOARD_BUTTONS) {
		return;
	}
	static const bool debug = SDL_getenv("GGC_TOUCH_DEBUG") != NULL;
	if (debug) {
		std::fprintf(stderr, "[touch] key %d %s (focus %d acquired %d captured %d capture-state %d)\n", dik, down ? "down" : "up",
			InputFocusState ? 1 : 0, InputAcquiredState ? 1 : 0, Captured ? 1 : 0, CapturedState ? 1 : 0);
	}
	if (down) {
		if (!KeyboardHeld[dik]) {
			KeyboardPressed[dik] = true;
		}
		KeyboardHeld[dik] = true;
		PendingLastKeyPressed = dik;
	} else {
		if (KeyboardHeld[dik]) {
			KeyboardReleased[dik] = true;
		}
		KeyboardHeld[dik] = false;
	}
}

void DirectInput::Touch_Mouse_Button(int index, bool down)
{
	std::lock_guard<std::recursive_mutex> lock(InputMutex);
	if (index < 0 || index >= NUM_MOUSE_BUTTONS) {
		return;
	}
	if (down) {
		if (!MouseHeld[index]) {
			MousePressed[index] = true;
		}
		MouseHeld[index] = true;
	} else {
		if (MouseHeld[index]) {
			MouseReleased[index] = true;
		}
		MouseHeld[index] = false;
	}
}

void DirectInput::Touch_Cursor(float x, float y)
{
	std::lock_guard<std::recursive_mutex> lock(InputMutex);
	PendingCursorPos.X = x;
	PendingCursorPos.Y = y;
}

void DirectInput::Touch_Mouse_Motion(float dx, float dy)
{
	std::lock_guard<std::recursive_mutex> lock(InputMutex);
	// Mouse counts are whole numbers: keep the fractions for the next move.
	TouchMotionRemainderX += dx;
	TouchMotionRemainderY += dy;
	const float whole_x = std::trunc(TouchMotionRemainderX);
	const float whole_y = std::trunc(TouchMotionRemainderY);
	TouchMotionRemainderX -= whole_x;
	TouchMotionRemainderY -= whole_y;
	PendingMouseAxis[MOUSE_X_AXIS] += static_cast<int32_t>(whole_x);
	PendingMouseAxis[MOUSE_Y_AXIS] += static_cast<int32_t>(whole_y);
}

void DirectInput::Touch_Wheel(int amount)
{
	std::lock_guard<std::recursive_mutex> lock(InputMutex);
	PendingMouseAxis[MOUSE_Z_AXIS] += amount;
}

void DirectInput::Touch_Focus(void)
{
	// A phone shell may never hand a keyboard focus to a touch-only app: a finger on the window is
	// proof enough that it is in front.
	std::lock_guard<std::recursive_mutex> lock(InputMutex);
	if (!InputFocusState) {
		DirectInput::Handle_Focus_Change(true);
	}
	GameInFocus = true;
}

void DirectInput::Read( void )
{
	// ubuntu-touch: scripted touch input, delayed releases of the touch controls.
	TouchControls::Update();

	SDL_PumpEvents();

	if (!InputFocusState) {
		return;
	}

	if (!Captured && InputFocusState) {
		Acquire();
	}

	if (!Captured) {
		return;
	}

	Update_Capture_Mode();
	ReadKeyboard();
	ReadMouse();
	ReadJoystick();
	Update_Double_Clicks();
}

void DirectInput::Eat_Mouse_Held_States (void)
{
	if (	(DIMouseButtons[BUTTON_MOUSE_LEFT & 0xFF] & DI_BUTTON_HELD) ||
			(DIMouseButtons[BUTTON_MOUSE_LEFT & 0xFF] & DI_BUTTON_HIT))
	{
		EatMouseHeld = true;
	}
}

void DirectInput::Reset_Cursor_Pos (const Vector2 &pos)
{
	CursorPos.X = pos.X;
	CursorPos.Y = pos.Y;

	std::lock_guard<std::recursive_mutex> lock(InputMutex);
	PendingCursorPos.X = pos.X;
	PendingCursorPos.Y = pos.Y;
}

void	DirectInput::Update_Double_Clicks (void)
{
	const float time_delta = TimeManager::Get_Frame_Real_Seconds();
	for (int index = 0; index < NUM_KEYBOARD_BUTTONS; ++index) {
		ButtonLastHitTime[index] += time_delta;

		if (DIKeyboardButtons[index] & DI_BUTTON_HIT) {
			if (ButtonLastHitTime[index] <= BUTTON_DOUBLE_THRESHHOLD) {
				DIKeyboardButtons[index] |= BUTTON_BIT_DOUBLE;
			}
			ButtonLastHitTime[index] = 0.0f;
		}
	}
}
