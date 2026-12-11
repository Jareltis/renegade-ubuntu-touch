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

// ubuntu-touch: touchscreen controls, see touchcontrols.h.

#include "touchcontrols.h"

#include "BINKMovie.h"
#include "ccamera.h"
#include "combat.h"
#include "gametype.h"
#include "directinput.h"
#include "soldier.h"
#include "input.h"
#include "dinput.h"
#include "render2d.h"
#include "render2dsentence.h"
#include "registry.h"
#include "screenkeyboard.h"
#include "stylemgr.h"
#include "win.h"
#include "ww3d2/assetmgr.h"
#include "ww3d2/bgfxrenderer.h"
#include "ww3d2/presentrotation.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace
{
	// ------------------------------------------------------------------------------------------
	// Settings
	// ------------------------------------------------------------------------------------------

	bool Env_Flag(const char *name, bool fallback)
	{
		const char *value = std::getenv(name);
		if (value == nullptr || value[0] == '\0') {
			return fallback;
		}
		return std::atoi(value) != 0;
	}

	float Env_Float(const char *name, float fallback)
	{
		const char *value = std::getenv(name);
		if (value == nullptr || value[0] == '\0') {
			return fallback;
		}
		const float parsed = static_cast<float>(std::atof(value));
		return (parsed > 0.0f) ? parsed : fallback;
	}

	bool Debug()
	{
		static int debug = -1;
		if (debug < 0) {
			debug = Env_Flag("GGC_TOUCH_DEBUG", false) ? 1 : 0;
		}
		return debug != 0;
	}

	// The player's settings (Options -> Touch Controls), in the game's registry.
	const char *const SettingsKey = "Software\\Westwood\\Renegade\\Touch";
	TouchControls::Settings CurrentSettings = TouchControls::Default_Settings();
	bool SettingsLoaded = false;
	int SettingsGeneration = 1; // changes with every new setting: the layout and the labels follow

	int Clamp_Setting(int value)
	{
		return std::max(0, std::min(100, value));
	}

	const TouchControls::Settings &Current_Settings()
	{
		if (!SettingsLoaded) {
			SettingsLoaded = true;
			if (RegistryClass::Exists(SettingsKey)) {
				RegistryClass registry(SettingsKey, false);
				if (registry.Is_Valid()) {
					CurrentSettings.LookSpeed = Clamp_Setting(registry.Get_Int("LookSpeed", CurrentSettings.LookSpeed));
					CurrentSettings.ButtonSize = Clamp_Setting(registry.Get_Int("ButtonSize", CurrentSettings.ButtonSize));
					CurrentSettings.Opacity = Clamp_Setting(registry.Get_Int("Opacity", CurrentSettings.Opacity));
					CurrentSettings.LeftHanded = registry.Get_Int("LeftHanded", CurrentSettings.LeftHanded ? 1 : 0) != 0;
				}
			}
			++SettingsGeneration;
		}
		return CurrentSettings;
	}

	// 50 -> 1, every 25 doubles or halves: 0.25 .. 4
	float Look_Speed_Setting()
	{
		return std::pow(2.0f, (Current_Settings().LookSpeed - 50) / 25.0f);
	}

	// 70 % .. 130 %
	float Button_Scale()
	{
		return 0.7f + 0.6f * Current_Settings().ButtonSize / 100.0f;
	}

	bool Left_Handed()
	{
		return Current_Settings().LeftHanded;
	}

	// A colour with its alpha scaled by the opacity setting (a quarter .. all).
	uint32_t Faded(uint32_t argb)
	{
		const float factor = 0.25f + 0.75f * Current_Settings().Opacity / 100.0f;
		const uint32_t alpha = static_cast<uint32_t>(static_cast<float>(argb >> 24) * factor + 0.5f);
		return (argb & 0x00FFFFFFu) | (std::min<uint32_t>(alpha, 255u) << 24);
	}

	// ------------------------------------------------------------------------------------------
	// Actions and the keys bound to them
	// ------------------------------------------------------------------------------------------

	enum Action
	{
		ACT_NONE,
		ACT_FIRE,
		ACT_ALT_FIRE,
		ACT_JUMP,
		ACT_CROUCH,
		ACT_RELOAD,
		ACT_USE,
		ACT_NEXT_WEAPON,
		ACT_PREV_WEAPON,
		ACT_MENU,
		ACT_OBJECTIVES,
		ACT_MAP,
		ACT_VIEW,
		ACT_ZOOM_IN,
		ACT_ZOOM_OUT,
		ACT_MOVE_FORWARD,
		ACT_MOVE_BACKWARD,
		ACT_MOVE_LEFT,
		ACT_MOVE_RIGHT,
		ACT_WALK,
		ACT_CHAT,
		ACT_TEAM_CHAT,
		ACT_SCORE,
		ACT_COUNT
	};

	struct ActionBinding
	{
		InputFunction Function;
		int FallbackKey; // DIK code or a DirectInput mouse button id, used when nothing is bound
	};

	const ActionBinding &Binding_For(Action action)
	{
		static const ActionBinding bindings[ACT_COUNT] = {
			{ INPUT_FUNCTION_COUNT, 0 },                                         // ACT_NONE
			{ INPUT_FUNCTION_FIRE_WEAPON_PRIMARY, DirectInput::BUTTON_MOUSE_LEFT },
			{ INPUT_FUNCTION_FIRE_WEAPON_SECONDARY, DirectInput::BUTTON_MOUSE_RIGHT },
			{ INPUT_FUNCTION_JUMP, DIK_SPACE },
			{ INPUT_FUNCTION_CROUCH, DIK_C },
			{ INPUT_FUNCTION_RELOAD_WEAPON, DIK_R },
			{ INPUT_FUNCTION_ACTION, DIK_E },
			{ INPUT_FUNCTION_NEXT_WEAPON, DIK_RETURN },
			{ INPUT_FUNCTION_PREV_WEAPON, DIK_APOSTROPHE },
			{ INPUT_FUNCTION_MENU_TOGGLE, DIK_ESCAPE },
			{ INPUT_FUNCTION_EVA_MISSION_OBJECTIVES_TOGGLE, DIK_TAB },
			{ INPUT_FUNCTION_EVA_MAP_SCREEN, DIK_M },
			{ INPUT_FUNCTION_FIRST_PERSON_TOGGLE, DIK_F },
			{ INPUT_FUNCTION_ZOOM_IN, DIK_T },
			{ INPUT_FUNCTION_ZOOM_OUT, DIK_G },
			{ INPUT_FUNCTION_MOVE_FORWARD, DIK_W },
			{ INPUT_FUNCTION_MOVE_BACKWARD, DIK_S },
			{ INPUT_FUNCTION_MOVE_LEFT, DIK_A },
			{ INPUT_FUNCTION_MOVE_RIGHT, DIK_D },
			{ INPUT_FUNCTION_WALK_MODE, DIK_LSHIFT },
			{ INPUT_FUNCTION_BEGIN_PUBLIC_MESSAGE, DIK_F2 },
			{ INPUT_FUNCTION_BEGIN_TEAM_MESSAGE, DIK_F3 },
			{ INPUT_FUNCTION_BATTLE_INFO_TOGGLE, DIK_K },
		};
		return bindings[(action >= 0 && action < ACT_COUNT) ? action : ACT_NONE];
	}

	// What a press of the action goes out as: a key, a mouse button or a wheel notch.
	enum OutputKind { OUT_NONE, OUT_KEY, OUT_MOUSE, OUT_WHEEL };
	struct Output
	{
		OutputKind Kind;
		int Code;
	};

	Output Classify_Key(int key)
	{
		if (key > 0 && key < DirectInput::NUM_KEYBOARD_BUTTONS) {
			return { OUT_KEY, key };
		}
		if (key >= DirectInput::BUTTON_MOUSE_LEFT && key <= DirectInput::BUTTON_MOUSE_CENTER) {
			return { OUT_MOUSE, key - DirectInput::BUTTON_MOUSE_FIRST };
		}
		if (key == Input::SLIDER_MOUSE_WHEEL_FORWARD) {
			return { OUT_WHEEL, 1 };
		}
		if (key == Input::SLIDER_MOUSE_WHEEL_BACKWARD) {
			return { OUT_WHEEL, -1 };
		}
		return { OUT_NONE, 0 };
	}

	Output Output_For(Action action)
	{
		const ActionBinding &binding = Binding_For(action);
		if (binding.Function >= INPUT_FUNCTION_COUNT) {
			return { OUT_NONE, 0 };
		}
		// Prefer a binding that can be held (key or button) over a wheel notch.
		const int candidates[2] = {
			Input::Get_Primary_Key_For_Function(binding.Function),
			Input::Get_Secondary_Key_For_Function(binding.Function),
		};
		Output wheel = { OUT_NONE, 0 };
		for (int key : candidates) {
			const Output out = Classify_Key(key);
			if (out.Kind == OUT_KEY || out.Kind == OUT_MOUSE) {
				return out;
			}
			if (out.Kind == OUT_WHEEL && wheel.Kind == OUT_NONE) {
				wheel = out;
			}
		}
		if (wheel.Kind != OUT_NONE) {
			return wheel;
		}
		return Classify_Key(binding.FallbackKey);
	}

	// Presses are counted per output, so two fingers on things that share a key do not release it
	// early. Releases are held back until the press has lasted a few frames: a tap shorter than a frame
	// would otherwise reach the game as "released" without ever being "held".
	const Uint64 MinimumHoldMs = 90;

	struct HeldOutput
	{
		Output Out;
		int Count;
		Uint64 PressedAt;
		bool ReleasePending;
	};
	std::vector<HeldOutput> Held;

	HeldOutput *Find_Held(const Output &out)
	{
		for (HeldOutput &held : Held) {
			if (held.Out.Kind == out.Kind && held.Out.Code == out.Code) {
				return &held;
			}
		}
		return nullptr;
	}

	void Emit(const Output &out, bool down)
	{
		switch (out.Kind) {
			case OUT_KEY:
				DirectInput::Touch_Key(out.Code, down);
				break;
			case OUT_MOUSE:
				DirectInput::Touch_Mouse_Button(out.Code, down);
				break;
			default:
				break;
		}
	}

	void Press_Output(const Output &out, bool down)
	{
		if (out.Kind == OUT_NONE) {
			return;
		}
		if (out.Kind == OUT_WHEEL) {
			if (down) {
				DirectInput::Touch_Wheel(out.Code);
			}
			return;
		}
		HeldOutput *held = Find_Held(out);
		if (down) {
			if (held == nullptr) {
				Held.push_back({ out, 1, SDL_GetTicks(), false });
				Emit(out, true);
			} else {
				if (held->Count == 0 || held->ReleasePending) {
					if (!held->ReleasePending) {
						Emit(out, true);
					}
					held->PressedAt = SDL_GetTicks();
				}
				held->ReleasePending = false;
				++held->Count;
			}
		} else if (held != nullptr && held->Count > 0) {
			--held->Count;
			if (held->Count == 0) {
				held->ReleasePending = true; // released in Update() once the minimum hold is over
			}
		}
	}

	void Press(Action action, bool down)
	{
		const Output out = Output_For(action);
		if (Debug()) {
			std::fprintf(stderr, "[touch] action %d %s -> kind %d code %d\n", static_cast<int>(action), down ? "down" : "up",
				static_cast<int>(out.Kind), out.Code);
		}
		Press_Output(out, down);
	}

	void Flush_Releases(bool force)
	{
		const Uint64 now = SDL_GetTicks();
		for (HeldOutput &held : Held) {
			if (held.ReleasePending && (force || now - held.PressedAt >= MinimumHoldMs)) {
				Emit(held.Out, false);
				held.ReleasePending = false;
				held.Count = 0;
			}
		}
		Held.erase(std::remove_if(Held.begin(), Held.end(),
			[](const HeldOutput &held) { return held.Count == 0 && !held.ReleasePending; }), Held.end());
	}

	void Release_Everything()
	{
		for (HeldOutput &held : Held) {
			if (held.Count > 0 || held.ReleasePending) {
				Emit(held.Out, false);
			}
		}
		Held.clear();
	}

	// ------------------------------------------------------------------------------------------
	// Screen geometry
	// ------------------------------------------------------------------------------------------

	SDL_Window *Main_Window()
	{
		return reinterpret_cast<SDL_Window *>(MainWindow);
	}

	// Finger position (0..1 of the window) -> the game's screen pixels (the logical picture).
	bool Finger_To_Screen(float nx, float ny, float &x, float &y)
	{
		SDL_Window *window = Main_Window();
		int pw = 0;
		int ph = 0;
		if (window == nullptr || !SDL_GetWindowSizeInPixels(window, &pw, &ph) || pw <= 0 || ph <= 0) {
			return false;
		}
		const float px = nx * static_cast<float>(pw);
		const float py = ny * static_cast<float>(ph);
		if (GgcPresentRotation::Active()) {
			GgcPresentRotation::ToLogical(px, py, static_cast<float>(pw), static_cast<float>(ph), x, y);
		} else {
			x = px;
			y = py;
		}
		return true;
	}

	float Screen_Width()
	{
		return Render2DClass::Get_Screen_Resolution().Width();
	}

	float Screen_Height()
	{
		return Render2DClass::Get_Screen_Resolution().Height();
	}

	// ------------------------------------------------------------------------------------------
	// On-screen buttons (shooter mode)
	// ------------------------------------------------------------------------------------------

	struct Button
	{
		Action Act;
		const wchar_t *Label;
		float X;          // centre, screen pixels
		float Y;
		float R;          // touch and draw radius
		bool Toggle;      // CROUCH: a tap switches it on and off
		bool Look;        // FIRE: dragging on it also looks around
		bool Small;       // the top row
		int Fingers;      // fingers on it now
		bool ToggledOn;
	};

	std::vector<Button> Buttons;
	float LayoutWidth = 0.0f;
	float LayoutHeight = 0.0f;
	int LayoutGeneration = 0;

	void Layout_Buttons()
	{
		const float w = Screen_Width();
		const float h = Screen_Height();
		Current_Settings();
		if (w <= 0.0f || h <= 0.0f
			|| (w == LayoutWidth && h == LayoutHeight && LayoutGeneration == SettingsGeneration && !Buttons.empty())) {
			return;
		}
		LayoutGeneration = SettingsGeneration;
		// Keep the state of toggles across a re-layout (the window can change size at any time).
		bool crouch_on = false;
		for (const Button &button : Buttons) {
			if (button.Act == ACT_CROUCH) {
				crouch_on = button.ToggledOn;
			}
		}
		LayoutWidth = w;
		LayoutHeight = h;
		// One percent of the screen height, times the player's button size.
		const float u = h / 100.0f * Button_Scale();
		Buttons.clear();
		const auto add = [&](Action act, const wchar_t *label, float x, float y, float r, bool toggle, bool look, bool small) {
			Button button = { act, label, x, y, r, toggle, look, small, 0, false };
			Buttons.push_back(button);
		};
		// The thumb cluster sits in the bottom corner on the thumb's side (right, or left for the
		// left-handed layout); the corner itself stays free for the HUD's weapon box / radar.
		const bool left_handed = Left_Handed();
		const auto thumb_x = [&](float from_edge) {
			return left_handed ? from_edge * u : w - from_edge * u;
		};
		add(ACT_FIRE, L"FIRE", thumb_x(26.0f), h - 36.0f * u, 12.0f * u, false, true, false);
		add(ACT_ALT_FIRE, L"ALT", thumb_x(47.0f), h - 50.0f * u, 7.0f * u, false, true, false);
		add(ACT_RELOAD, L"RELOAD", thumb_x(50.0f), h - 30.0f * u, 6.5f * u, false, false, false);
		add(ACT_CROUCH, L"CROUCH", thumb_x(50.0f), h - 12.0f * u, 6.5f * u, true, false, false);
		add(ACT_JUMP, L"JUMP", thumb_x(9.0f), h - 48.0f * u, 7.5f * u, false, false, false);
		add(ACT_USE, L"USE", thumb_x(28.0f), h - 60.0f * u, 7.0f * u, false, false, false);
		add(ACT_NEXT_WEAPON, L"WPN>", thumb_x(9.0f), h - 72.0f * u, 6.0f * u, false, false, false);
		add(ACT_PREV_WEAPON, L"<WPN", thumb_x(24.0f), h - 80.0f * u, 6.0f * u, false, false, false);
		// The top row, on the right in both layouts: the top left is where the game shows its messages.
		add(ACT_MENU, L"MENU", w - 7.0f * u, 7.0f * u, 5.5f * u, false, false, true);
		add(ACT_VIEW, L"VIEW", w - 20.0f * u, 7.0f * u, 5.5f * u, false, false, true);
		add(ACT_OBJECTIVES, L"OBJ", w - 33.0f * u, 7.0f * u, 5.5f * u, false, false, true);
		add(ACT_MAP, L"MAP", w - 46.0f * u, 7.0f * u, 5.5f * u, false, false, true);
		// Multiplayer only (see Button_Visible): chat lines (they bring the phone's keyboard up) and the
		// score table.
		add(ACT_CHAT, L"CHAT", w - 59.0f * u, 7.0f * u, 5.5f * u, false, false, true);
		add(ACT_TEAM_CHAT, L"TEAM", w - 72.0f * u, 7.0f * u, 5.5f * u, false, false, true);
		add(ACT_SCORE, L"SCORE", w - 85.0f * u, 7.0f * u, 5.5f * u, false, false, true);
		// Scope zoom: only while looking through a sniper scope (see Button_Visible).
		add(ACT_ZOOM_IN, L"ZOOM+", thumb_x(66.0f), h - 62.0f * u, 6.0f * u, false, false, false);
		add(ACT_ZOOM_OUT, L"ZOOM-", thumb_x(66.0f), h - 42.0f * u, 6.0f * u, false, false, false);
		for (Button &button : Buttons) {
			if (button.Act == ACT_CROUCH) {
				button.ToggledOn = crouch_on;
			}
		}
	}

	bool Button_Visible(const Button &button)
	{
		if (button.Act == ACT_ZOOM_IN || button.Act == ACT_ZOOM_OUT) {
			return COMBAT_CAMERA != nullptr && COMBAT_CAMERA->Is_Star_Sniping();
		}
		if (button.Act == ACT_CHAT || button.Act == ACT_TEAM_CHAT || button.Act == ACT_SCORE) {
			return !IS_MISSION;
		}
		return true;
	}

	int Button_At(float x, float y)
	{
		// The nearest button whose (slightly enlarged) circle contains the point.
		int best = -1;
		float best_distance = 0.0f;
		for (size_t i = 0; i < Buttons.size(); ++i) {
			const Button &button = Buttons[i];
			if (!Button_Visible(button) && button.Fingers == 0) {
				continue;
			}
			const float dx = x - button.X;
			const float dy = y - button.Y;
			const float distance = std::sqrt(dx * dx + dy * dy);
			if (distance <= button.R * 1.15f && (best < 0 || distance < best_distance)) {
				best = static_cast<int>(i);
				best_distance = distance;
			}
		}
		return best;
	}

	// ------------------------------------------------------------------------------------------
	// Fingers
	// ------------------------------------------------------------------------------------------

	enum Role
	{
		ROLE_NONE,
		ROLE_POINTER,  // menus: the mouse
		ROLE_SCROLL,   // menus: second finger, the pair scrolls
		ROLE_STICK,    // game: movement stick
		ROLE_LOOK,     // game: looking around
		ROLE_BUTTON    // game: on a button
	};

	struct Finger
	{
		SDL_FingerID Id;
		Role FingerRole;
		int ButtonIndex;
		float X;
		float Y;
		float StartX;
		float StartY;
		float LastX;
		float LastY;
		Uint64 DownTicks;
		bool Active;
	};

	const int MaxFingers = 10;
	Finger Fingers[MaxFingers];

	Finger *Find_Finger(SDL_FingerID id)
	{
		for (Finger &finger : Fingers) {
			if (finger.Active && finger.Id == id) {
				return &finger;
			}
		}
		return nullptr;
	}

	Finger *New_Finger(SDL_FingerID id)
	{
		for (Finger &finger : Fingers) {
			if (!finger.Active) {
				finger = Finger();
				finger.Id = id;
				finger.Active = true;
				finger.ButtonIndex = -1;
				return &finger;
			}
		}
		return nullptr;
	}

	int Active_Finger_Count(Role role)
	{
		int count = 0;
		for (const Finger &finger : Fingers) {
			if (finger.Active && finger.FingerRole == role) {
				++count;
			}
		}
		return count;
	}

	// Movement stick
	struct Stick
	{
		bool Active;
		SDL_FingerID Id;
		float CenterX;
		float CenterY;
		float KnobX;
		float KnobY;
		bool Forward;
		bool Backward;
		bool Left;
		bool Right;
		bool Walk;
	};
	Stick MoveStick = {};

	float Stick_Radius()
	{
		return Screen_Height() * 0.12f * Button_Scale();
	}

	// Where a finger brings up the stick: the thumb's side of the screen below the top row.
	bool In_Stick_Area(float x, float y)
	{
		const float w = Screen_Width();
		const bool side = Left_Handed() ? (x > w * 0.55f) : (x < w * 0.45f);
		return side && y > Screen_Height() * 0.14f;
	}

	// Where the stick is drawn while no thumb is on it: above the radar (or the weapon box).
	void Stick_Hint_Position(float &x, float &y)
	{
		const float offset = Screen_Height() * 0.32f;
		x = Left_Handed() ? Screen_Width() - offset : offset;
		y = Screen_Height() * 0.58f;
	}

	void Set_Stick_Key(bool &state, bool want, Action action)
	{
		if (state != want) {
			state = want;
			Press(action, want);
		}
	}

	void Update_Stick(float x, float y)
	{
		const float radius = Stick_Radius();
		float dx = x - MoveStick.CenterX;
		float dy = y - MoveStick.CenterY;
		float length = std::sqrt(dx * dx + dy * dy);
		// The stick follows a thumb that slides beyond its rim.
		if (length > radius && length > 0.0f) {
			const float excess = length - radius;
			MoveStick.CenterX += dx / length * excess;
			MoveStick.CenterY += dy / length * excess;
			dx = x - MoveStick.CenterX;
			dy = y - MoveStick.CenterY;
			length = radius;
		}
		MoveStick.KnobX = x;
		MoveStick.KnobY = y;
		const bool engaged = length > radius * 0.22f;
		const float nx = engaged ? dx / length : 0.0f;
		const float ny = engaged ? dy / length : 0.0f;
		// 8 directions: a component above sin(22.5 deg) counts.
		const float threshold = 0.38f;
		Set_Stick_Key(MoveStick.Forward, engaged && ny < -threshold, ACT_MOVE_FORWARD);
		Set_Stick_Key(MoveStick.Backward, engaged && ny > threshold, ACT_MOVE_BACKWARD);
		Set_Stick_Key(MoveStick.Left, engaged && nx < -threshold, ACT_MOVE_LEFT);
		Set_Stick_Key(MoveStick.Right, engaged && nx > threshold, ACT_MOVE_RIGHT);
		// A small push walks, a full one runs.
		Set_Stick_Key(MoveStick.Walk, engaged && length < radius * 0.6f, ACT_WALK);
	}

	void Release_Stick()
	{
		Set_Stick_Key(MoveStick.Forward, false, ACT_MOVE_FORWARD);
		Set_Stick_Key(MoveStick.Backward, false, ACT_MOVE_BACKWARD);
		Set_Stick_Key(MoveStick.Left, false, ACT_MOVE_LEFT);
		Set_Stick_Key(MoveStick.Right, false, ACT_MOVE_RIGHT);
		Set_Stick_Key(MoveStick.Walk, false, ACT_WALK);
		MoveStick.Active = false;
	}

	// Looking around: finger travel in screen pixels -> mouse counts.
	void Look(float dx, float dy)
	{
		static const float speed = Env_Float("GGC_TOUCH_LOOK_SPEED", 1.0f);
		// The picture may be drawn smaller than the window (render scale): a finger travel then covers
		// fewer screen pixels; look speed should follow the physical travel instead.
		const float scale = GgcPresentRotation::Active() ? GgcPresentRotation::Scale() : 1.0f;
		// 0.5: a swipe over a tenth of the screen width turns the view by about 20 degrees at the
		// game's default mouse sensitivity.
		const float factor = speed * Look_Speed_Setting() * 0.5f / ((scale > 0.0f) ? scale : 1.0f);
		DirectInput::Touch_Mouse_Motion(dx * factor, dy * factor);
	}

	// Menu pointer
	bool PointerButtonDown = false;
	float ScrollAccumulator = 0.0f;
	float ScrollLastY = 0.0f;

	// Which mode the fingers were laid down in; a mode change lets go of everything.
	bool ShooterModeAtLastEvent = false;

	bool Shooter_Mode()
	{
		// The game takes no input of its own during in-game cinematics (Input::Update), so the
		// controls are hidden then; also while a movie plays (a tap skips it) and while there is no
		// soldier to steer (a dedicated server's own screen, between levels, waiting to respawn).
		return Input::Is_Shooter_Mode_Enabled()
			&& BINKMovie::Is_Complete()
			&& COMBAT_STAR != nullptr
			&& !(COMBAT_CAMERA != nullptr && COMBAT_CAMERA->Is_In_Cinematic());
	}

	void Release_All_Fingers()
	{
		for (Finger &finger : Fingers) {
			finger.Active = false;
		}
		for (Button &button : Buttons) {
			button.Fingers = 0;
		}
		Release_Stick();
		if (PointerButtonDown) {
			DirectInput::Touch_Mouse_Button(0, false);
			PointerButtonDown = false;
		}
		Release_Everything();
	}

	void Finger_Down(SDL_FingerID id, float x, float y)
	{
		Finger *finger = New_Finger(id);
		if (finger == nullptr) {
			return;
		}
		finger->X = finger->StartX = finger->LastX = x;
		finger->Y = finger->StartY = finger->LastY = y;
		finger->DownTicks = SDL_GetTicks();
		DirectInput::Touch_Focus();

		if (!Shooter_Mode()) {
			if (Active_Finger_Count(ROLE_POINTER) == 0 && Active_Finger_Count(ROLE_SCROLL) == 0) {
				finger->FingerRole = ROLE_POINTER;
				DirectInput::Touch_Cursor(x, y);
				DirectInput::Touch_Mouse_Button(0, true);
				PointerButtonDown = true;
				// a tap on a text field brings the phone's keyboard up, anywhere else sends it away
				ScreenKeyboard::On_Tap(x, y);
			} else {
				// A second finger: the pair scrolls. Let go of the button where the first one is (a
				// list row under it may take that as a click, which is what a tap on it would do).
				finger->FingerRole = ROLE_SCROLL;
				if (PointerButtonDown) {
					DirectInput::Touch_Mouse_Button(0, false);
					PointerButtonDown = false;
				}
				ScrollAccumulator = 0.0f;
				ScrollLastY = y;
			}
			if (Debug()) {
				std::fprintf(stderr, "[touch] menu finger %d at %.0f,%.0f\n", static_cast<int>(finger->FingerRole), x, y);
			}
			return;
		}

		Layout_Buttons();
		const int button_index = Button_At(x, y);
		if (button_index >= 0) {
			Button &button = Buttons[button_index];
			finger->FingerRole = ROLE_BUTTON;
			finger->ButtonIndex = button_index;
			++button.Fingers;
			if (button.Toggle) {
				button.ToggledOn = !button.ToggledOn;
				Press(button.Act, button.ToggledOn);
			} else if (button.Fingers == 1) {
				Press(button.Act, true);
			}
			if (button.Act == ACT_CHAT || button.Act == ACT_TEAM_CHAT) {
				ScreenKeyboard::Show_For_Next_Field();
			}
		} else if (!MoveStick.Active && In_Stick_Area(x, y)) {
			finger->FingerRole = ROLE_STICK;
			MoveStick.Active = true;
			MoveStick.Id = id;
			MoveStick.CenterX = x;
			MoveStick.CenterY = y;
			Update_Stick(x, y);
		} else {
			finger->FingerRole = ROLE_LOOK;
		}
		if (Debug()) {
			std::fprintf(stderr, "[touch] game finger role %d button %d at %.0f,%.0f\n",
				static_cast<int>(finger->FingerRole), finger->ButtonIndex, x, y);
		}
	}

	void Finger_Move(SDL_FingerID id, float x, float y)
	{
		Finger *finger = Find_Finger(id);
		if (finger == nullptr) {
			return;
		}
		const float dx = x - finger->LastX;
		const float dy = y - finger->LastY;
		finger->X = x;
		finger->Y = y;
		finger->LastX = x;
		finger->LastY = y;
		switch (finger->FingerRole) {
			case ROLE_POINTER:
				DirectInput::Touch_Cursor(x, y);
				break;
			case ROLE_SCROLL: {
				// One wheel notch per few percent of the screen height, list content follows the fingers.
				const float notch = Screen_Height() * 0.06f;
				ScrollAccumulator += y - ScrollLastY;
				ScrollLastY = y;
				while (ScrollAccumulator >= notch) {
					DirectInput::Touch_Wheel(1);
					ScrollAccumulator -= notch;
				}
				while (ScrollAccumulator <= -notch) {
					DirectInput::Touch_Wheel(-1);
					ScrollAccumulator += notch;
				}
				break;
			}
			case ROLE_STICK:
				Update_Stick(x, y);
				break;
			case ROLE_LOOK:
				Look(dx, dy);
				break;
			case ROLE_BUTTON:
				if (finger->ButtonIndex >= 0 && finger->ButtonIndex < static_cast<int>(Buttons.size())
					&& Buttons[finger->ButtonIndex].Look) {
					Look(dx, dy);
				}
				break;
			default:
				break;
		}
	}

	void Finger_Up(SDL_FingerID id, float x, float y)
	{
		Finger *finger = Find_Finger(id);
		if (finger == nullptr) {
			return;
		}
		switch (finger->FingerRole) {
			case ROLE_POINTER:
				DirectInput::Touch_Cursor(x, y);
				if (PointerButtonDown) {
					DirectInput::Touch_Mouse_Button(0, false);
					PointerButtonDown = false;
				}
				break;
			case ROLE_STICK:
				Release_Stick();
				break;
			case ROLE_BUTTON:
				if (finger->ButtonIndex >= 0 && finger->ButtonIndex < static_cast<int>(Buttons.size())) {
					Button &button = Buttons[finger->ButtonIndex];
					if (button.Fingers > 0) {
						--button.Fingers;
					}
					if (!button.Toggle && button.Fingers == 0) {
						Press(button.Act, false);
					}
				}
				break;
			default:
				break;
		}
		finger->Active = false;
	}

	// ------------------------------------------------------------------------------------------
	// Scripted and live test input
	// ------------------------------------------------------------------------------------------

	enum ScriptKind { SCRIPT_DOWN, SCRIPT_MOVE, SCRIPT_UP, SCRIPT_KEY_DOWN, SCRIPT_KEY_UP };
	struct ScriptEvent
	{
		Uint64 TimeMs;
		ScriptKind Kind;
		SDL_FingerID FingerId;
		float X;
		float Y;
		int Key;
		bool Logical;	// X, Y are fractions of the game's picture, not of the window
	};
	std::vector<ScriptEvent> Script;
	size_t ScriptNext = 0;
	Uint64 ScriptStart = 0;
	bool ScriptLoaded = false;

	int Key_From_Name(const char *name)
	{
		struct NamedKey { const char *Name; int Dik; };
		static const NamedKey keys[] = {
			{ "esc", DIK_ESCAPE }, { "enter", DIK_RETURN }, { "space", DIK_SPACE }, { "tab", DIK_TAB },
			{ "backspace", DIK_BACK }, { "up", DIK_UP }, { "down", DIK_DOWN }, { "left", DIK_LEFT },
			{ "right", DIK_RIGHT }, { "shift", DIK_LSHIFT }, { "ctrl", DIK_LCONTROL },
			{ "f1", DIK_F1 }, { "f2", DIK_F2 }, { "f3", DIK_F3 }, { "f4", DIK_F4 }, { "f5", DIK_F5 },
			{ "f6", DIK_F6 }, { "f7", DIK_F7 }, { "f8", DIK_F8 }, { "f9", DIK_F9 }, { "f10", DIK_F10 },
			{ "a", DIK_A }, { "b", DIK_B }, { "c", DIK_C }, { "d", DIK_D }, { "e", DIK_E }, { "f", DIK_F },
			{ "g", DIK_G }, { "h", DIK_H }, { "i", DIK_I }, { "j", DIK_J }, { "k", DIK_K }, { "l", DIK_L },
			{ "m", DIK_M }, { "n", DIK_N }, { "o", DIK_O }, { "p", DIK_P }, { "q", DIK_Q }, { "r", DIK_R },
			{ "s", DIK_S }, { "t", DIK_T }, { "u", DIK_U }, { "v", DIK_V }, { "w", DIK_W }, { "x", DIK_X },
			{ "y", DIK_Y }, { "z", DIK_Z }, { "0", DIK_0 }, { "1", DIK_1 }, { "2", DIK_2 }, { "3", DIK_3 },
			{ "4", DIK_4 }, { "5", DIK_5 }, { "6", DIK_6 }, { "7", DIK_7 }, { "8", DIK_8 }, { "9", DIK_9 },
		};
		for (const NamedKey &key : keys) {
			if (std::strcmp(key.Name, name) == 0) {
				return key.Dik;
			}
		}
		const int number = std::atoi(name);
		return (number > 0 && number < DirectInput::NUM_KEYBOARD_BUTTONS) ? number : 0;
	}

	// "<ms> down|move|up <finger> <x> <y>"; times are offset by base_ms. ldown|lmove|lup: x, y are
	// fractions of the game's picture as seen (as in its screenshots), whatever the window's rotation:
	// the event is mapped to the window when it is due.
	bool Queue_Touch_Line(const char *line, Uint64 base_ms)
	{
		unsigned long long time_ms = 0;
		char kind[16] = { 0 };
		unsigned long long finger = 0;
		float x = 0.0f;
		float y = 0.0f;
		if (line[0] == '#' || std::sscanf(line, "%llu %15s %llu %f %f", &time_ms, kind, &finger, &x, &y) != 5) {
			return false;
		}
		ScriptEvent event = {};
		event.TimeMs = base_ms + time_ms;
		event.FingerId = static_cast<SDL_FingerID>(finger + 1);
		event.X = x;
		event.Y = y;
		event.Logical = (kind[0] == 'l');
		const char *base_kind = event.Logical ? kind + 1 : kind;
		if (std::strcmp(base_kind, "down") == 0) {
			event.Kind = SCRIPT_DOWN;
		} else if (std::strcmp(base_kind, "move") == 0) {
			event.Kind = SCRIPT_MOVE;
		} else if (std::strcmp(base_kind, "up") == 0) {
			event.Kind = SCRIPT_UP;
		} else {
			return false;
		}
		Script.push_back(event);
		return true;
	}

	void Sort_Pending_Script()
	{
		std::stable_sort(Script.begin() + static_cast<std::ptrdiff_t>(ScriptNext), Script.end(),
			[](const ScriptEvent &a, const ScriptEvent &b) { return a.TimeMs < b.TimeMs; });
	}

	void Load_Script()
	{
		ScriptLoaded = true;
		ScriptStart = SDL_GetTicks();
		const char *path = std::getenv("GGC_TOUCH_SCRIPT");
		if (path == nullptr || path[0] == '\0') {
			return;
		}
		FILE *file = std::fopen(path, "r");
		if (file == nullptr) {
			std::fprintf(stderr, "[touch] script '%s' cannot be opened\n", path);
			return;
		}
		char line[256];
		while (std::fgets(line, sizeof(line), file) != nullptr) {
			Queue_Touch_Line(line, 0);
		}
		std::fclose(file);
		Sort_Pending_Script();
		std::fprintf(stderr, "[touch] script '%s': %u events\n", path, static_cast<unsigned>(Script.size()));
	}

	bool (*LiveCommandHook)(const char *line) = nullptr;

	void Poll_Live_File(Uint64 elapsed)
	{
		static const char *live_path = std::getenv("GGC_TOUCH_LIVE");
		static long live_offset = 0;
		static unsigned poll_counter = 0;
		static std::string pending;
		if (live_path == nullptr || live_path[0] == '\0' || (poll_counter++ % 6) != 0) {
			return;
		}
		FILE *file = std::fopen(live_path, "r");
		if (file == nullptr) {
			return;
		}
		if (std::fseek(file, 0, SEEK_END) == 0) {
			const long size = std::ftell(file);
			if (size < live_offset) {
				live_offset = 0; // the file was truncated: start over
				pending.clear();
			}
			if (size > live_offset && std::fseek(file, live_offset, SEEK_SET) == 0) {
				char buffer[4096];
				size_t count = 0;
				while ((count = std::fread(buffer, 1, sizeof(buffer), file)) > 0) {
					pending.append(buffer, count);
					live_offset += static_cast<long>(count);
				}
			}
		}
		std::fclose(file);

		size_t queued = 0;
		size_t line_end = 0;
		while ((line_end = pending.find('\n')) != std::string::npos) {
			std::string line = pending.substr(0, line_end);
			pending.erase(0, line_end + 1);
			while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) {
				line.pop_back();
			}
			if (line.compare(0, 5, "shot ") == 0) {
				std::fprintf(stderr, "[touch] live: screenshot %s\n", line.c_str() + 5);
				BgfxRenderer::Request_Screen_Shot(line.c_str() + 5);
			} else if (line.compare(0, 4, "key ") == 0) {
				char name[32] = { 0 };
				int hold_ms = 120;
				if (std::sscanf(line.c_str() + 4, "%31s %d", name, &hold_ms) >= 1) {
					const int dik = Key_From_Name(name);
					if (dik > 0) {
						ScriptEvent down = {};
						down.TimeMs = elapsed;
						down.Kind = SCRIPT_KEY_DOWN;
						down.Key = dik;
						ScriptEvent up = down;
						up.TimeMs = elapsed + static_cast<Uint64>(std::max(hold_ms, 1));
						up.Kind = SCRIPT_KEY_UP;
						Script.push_back(down);
						Script.push_back(up);
						queued += 2;
					}
				}
			} else if (line.compare(0, 4, "log ") == 0) {
				std::fprintf(stderr, "[touch] live: %s\n", line.c_str() + 4);
			} else if (LiveCommandHook != nullptr && LiveCommandHook(line.c_str())) {
				// done by the game (Set_Live_Command_Hook)
			} else if (Queue_Touch_Line(line.c_str(), elapsed)) {
				++queued;
			}
		}
		if (queued > 0) {
			Sort_Pending_Script();
		}
	}

	void Run_Script()
	{
		if (!ScriptLoaded) {
			Load_Script();
		}
		const Uint64 elapsed = SDL_GetTicks() - ScriptStart;
		Poll_Live_File(elapsed);
		while (ScriptNext < Script.size() && Script[ScriptNext].TimeMs <= elapsed) {
			const ScriptEvent event = Script[ScriptNext++];
			switch (event.Kind) {
				case SCRIPT_KEY_DOWN:
				case SCRIPT_KEY_UP:
					DirectInput::Touch_Focus();
					DirectInput::Touch_Key(event.Key, event.Kind == SCRIPT_KEY_DOWN);
					break;
				default: {
					SDL_Event sdl_event = {};
					sdl_event.type = (event.Kind == SCRIPT_DOWN) ? SDL_EVENT_FINGER_DOWN
						: (event.Kind == SCRIPT_MOVE) ? SDL_EVENT_FINGER_MOTION : SDL_EVENT_FINGER_UP;
					sdl_event.tfinger.fingerID = event.FingerId;
					sdl_event.tfinger.x = event.X;
					sdl_event.tfinger.y = event.Y;
					if (event.Logical) {
						// the picture's point -> the window's point under the current rotation
						SDL_Window *window = Main_Window();
						int pw = 0;
						int ph = 0;
						if (window != nullptr && SDL_GetWindowSizeInPixels(window, &pw, &ph) && pw > 0 && ph > 0
							&& GgcPresentRotation::Active()) {
							int lw = 0;
							int lh = 0;
							GgcPresentRotation::LogicalSize(pw, ph, lw, lh);
							float px = 0.0f;
							float py = 0.0f;
							GgcPresentRotation::ToPhysical(event.X * static_cast<float>(lw), event.Y * static_cast<float>(lh),
								static_cast<float>(pw), static_cast<float>(ph), px, py);
							sdl_event.tfinger.x = px / static_cast<float>(pw);
							sdl_event.tfinger.y = py / static_cast<float>(ph);
						}
					}
					TouchControls::Handle_Event(sdl_event);
					break;
				}
			}
		}
		if (ScriptNext > 0 && ScriptNext == Script.size()) {
			Script.clear();
			ScriptNext = 0;
		}
	}

	// ------------------------------------------------------------------------------------------
	// Drawing
	// ------------------------------------------------------------------------------------------

	Render2DClass *ShapeRenderer = nullptr;
	struct Label
	{
		Render2DSentenceClass *Renderer;
		const wchar_t *Text;
		float X;
		float Y;
		bool Built;
	};
	std::vector<Label> Labels;
	float LabelsWidth = 0.0f;
	float LabelsHeight = 0.0f;
	int LabelsGeneration = 0;

	void Add_Disc(Render2DClass &renderer, float cx, float cy, float r, unsigned long color)
	{
		const int segments = 28;
		const Vector2 uv(0.0f, 0.0f);
		for (int i = 0; i < segments; ++i) {
			const float a0 = static_cast<float>(i) * 6.2831853f / static_cast<float>(segments);
			const float a1 = static_cast<float>(i + 1) * 6.2831853f / static_cast<float>(segments);
			renderer.Add_Tri(Vector2(cx, cy),
				Vector2(cx + std::cos(a0) * r, cy + std::sin(a0) * r),
				Vector2(cx + std::cos(a1) * r, cy + std::sin(a1) * r),
				uv, uv, uv, color);
		}
	}

	void Add_Ring(Render2DClass &renderer, float cx, float cy, float r, float width, unsigned long color)
	{
		const int segments = 28;
		for (int i = 0; i < segments; ++i) {
			const float a0 = static_cast<float>(i) * 6.2831853f / static_cast<float>(segments);
			const float a1 = static_cast<float>(i + 1) * 6.2831853f / static_cast<float>(segments);
			renderer.Add_Line(Vector2(cx + std::cos(a0) * r, cy + std::sin(a0) * r),
				Vector2(cx + std::cos(a1) * r, cy + std::sin(a1) * r), width, color);
		}
	}

	// The game's own fonts are sized for a monitor (their pixel size follows the screen height), which
	// makes them about a millimetre tall on a phone. The labels get their own font, a fixed share of
	// the screen height.
	FontCharsClass *LabelFont = nullptr;
	int LabelFontSize = 0;

	FontCharsClass *Label_Font()
	{
		const int size = std::max(8, static_cast<int>(Screen_Height() * 0.026f + 0.5f));
		if (LabelFont == nullptr || LabelFontSize != size) {
			FontCharsClass *font = WW3DAssetManager::Get_Instance()->Get_FontChars("Arial MT", size, true);
			if (font != nullptr) {
				REF_PTR_RELEASE(LabelFont);
				LabelFont = font;
				LabelFontSize = size;
			}
		}
		return (LabelFont != nullptr) ? LabelFont : StyleMgrClass::Peek_Font(StyleMgrClass::FONT_INGAME_TXT);
	}

	void Build_Labels()
	{
		if (LabelsWidth == LayoutWidth && LabelsHeight == LayoutHeight && LabelsGeneration == LayoutGeneration
			&& Labels.size() == Buttons.size()) {
			return;
		}
		FontCharsClass *font = Label_Font();
		if (font == nullptr) {
			return;
		}
		for (Label &label : Labels) {
			delete label.Renderer;
		}
		Labels.clear();
		for (const Button &button : Buttons) {
			Label label = { new Render2DSentenceClass(), button.Label, 0.0f, 0.0f, false };
			label.Renderer->Set_Font(font);
			const Vector2 extents = label.Renderer->Get_Text_Extents(button.Label);
			label.X = std::floor(button.X - extents.X * 0.5f);
			label.Y = std::floor(button.Y - extents.Y * 0.5f);
			label.Renderer->Build_Sentence(button.Label);
			label.Renderer->Set_Location(Vector2(label.X, label.Y));
			label.Renderer->Draw_Sentence(Faded(0xE0FFFFFFu));
			label.Built = true;
			Labels.push_back(label);
		}
		LabelsWidth = LayoutWidth;
		LabelsHeight = LayoutHeight;
		LabelsGeneration = LayoutGeneration;
	}
}

// ----------------------------------------------------------------------------------------------
// DirectInput side
// ----------------------------------------------------------------------------------------------

bool TouchControls::Is_Enabled()
{
	static int enabled = -1;
	if (enabled < 0) {
		enabled = Env_Flag("GGC_TOUCH_CONTROLS", false) ? 1 : 0;
	}
	return enabled != 0;
}

void TouchControls::Handle_Event(const SDL_Event &event)
{
	if (!Is_Enabled()) {
		return;
	}
	float x = 0.0f;
	float y = 0.0f;
	if (!Finger_To_Screen(event.tfinger.x, event.tfinger.y, x, y)) {
		return;
	}
	// A movie (intro, mission briefing) is skipped by a tap, as Enter or Escape would.
	if (!BINKMovie::Is_Complete()) {
		if (event.type == SDL_EVENT_FINGER_UP) {
			DirectInput::Touch_Focus();
			const Output enter = { OUT_KEY, DIK_RETURN };
			Press_Output(enter, true);
			Press_Output(enter, false);
			if (Debug()) {
				std::fprintf(stderr, "[touch] tap during a movie: Enter\n");
			}
		}
		return;
	}
	// Fingers laid down in one mode do not carry over into the other (opening the menu, a terminal,
	// a cinematic starting): let go of everything they held.
	const bool shooter = Shooter_Mode();
	if (shooter != ShooterModeAtLastEvent) {
		Release_All_Fingers();
		ShooterModeAtLastEvent = shooter;
		if (event.type != SDL_EVENT_FINGER_DOWN) {
			return;
		}
	}
	switch (event.type) {
		case SDL_EVENT_FINGER_DOWN:
			Finger_Down(event.tfinger.fingerID, x, y);
			break;
		case SDL_EVENT_FINGER_MOTION:
			Finger_Move(event.tfinger.fingerID, x, y);
			break;
		case SDL_EVENT_FINGER_UP:
		case SDL_EVENT_FINGER_CANCELED:
			Finger_Up(event.tfinger.fingerID, x, y);
			break;
		default:
			break;
	}
}

void TouchControls::Update()
{
	if (!Is_Enabled()) {
		return;
	}
	Run_Script();
	ScreenKeyboard::Update();
	if (Debug()) {
		static Uint64 next_report = 0;
		const Uint64 now = SDL_GetTicks();
		if (now >= next_report) {
			next_report = now + 1000;
			Vector3 position(0.0f, 0.0f, 0.0f);
			SoldierGameObj *star = CombatManager::Get_The_Star();
			if (star != nullptr) {
				star->Get_Position(&position);
			}
			std::fprintf(stderr, "[touch] state: shooter %d cinematic %d forward %.2f turn %.2f/%.2f star %d at %.1f %.1f %.1f\n",
				Input::Is_Shooter_Mode_Enabled() ? 1 : 0,
				(COMBAT_CAMERA != nullptr && COMBAT_CAMERA->Is_In_Cinematic()) ? 1 : 0,
				Input::Get_Amount(INPUT_FUNCTION_MOVE_FORWARD), Input::Get_Amount(INPUT_FUNCTION_TURN_LEFT),
				Input::Get_Amount(INPUT_FUNCTION_WEAPON_LEFT), star != nullptr ? 1 : 0, position.X, position.Y, position.Z);
		}
	}
	// The game left shooter mode without a finger event (a cinematic, the end of a level): let go.
	const bool shooter = Shooter_Mode();
	if (shooter != ShooterModeAtLastEvent) {
		Release_All_Fingers();
		ShooterModeAtLastEvent = shooter;
	}
	Flush_Releases(false);
}

void TouchControls::Focus_Lost()
{
	if (!Is_Enabled()) {
		return;
	}
	Release_All_Fingers();
	for (Button &button : Buttons) {
		button.ToggledOn = false;
	}
	std::fprintf(stderr, "[touch] window left the front: fingers and buttons let go\n");
}

void TouchControls::Render()
{
	if (!Is_Enabled() || !Shooter_Mode()) {
		return;
	}
	Layout_Buttons();
	if (Buttons.empty()) {
		return;
	}
	if (ShapeRenderer == nullptr) {
		ShapeRenderer = new Render2DClass();
	}
	Render2DClass &shapes = *ShapeRenderer;
	shapes.Reset();
	shapes.Set_Coordinate_Range(Render2DClass::Get_Screen_Resolution());
	shapes.Enable_Texturing(false);
	shapes.Enable_Alpha(true);

	const float line = std::max(1.0f, Screen_Height() * 0.004f);
	for (const Button &button : Buttons) {
		if (!Button_Visible(button)) {
			continue;
		}
		const bool lit = button.Fingers > 0 || (button.Toggle && button.ToggledOn);
		Add_Disc(shapes, button.X, button.Y, button.R, Faded(lit ? 0x70FFFFFFu : 0x40000000u));
		Add_Ring(shapes, button.X, button.Y, button.R, line, Faded(lit ? 0xE0FFFFFFu : 0x90FFFFFFu));
	}
	// The movement stick: where the thumb is, or a faint hint where it usually goes.
	const float radius = Stick_Radius();
	if (MoveStick.Active) {
		Add_Disc(shapes, MoveStick.CenterX, MoveStick.CenterY, radius, Faded(0x30000000u));
		Add_Ring(shapes, MoveStick.CenterX, MoveStick.CenterY, radius, line, Faded(0x90FFFFFFu));
		Add_Disc(shapes, MoveStick.KnobX, MoveStick.KnobY, radius * 0.42f, Faded(0x80FFFFFFu));
	} else {
		// Above and right of the radar (left of the weapon box in the left-handed layout).
		float hint_x = 0.0f;
		float hint_y = 0.0f;
		Stick_Hint_Position(hint_x, hint_y);
		Add_Ring(shapes, hint_x, hint_y, radius, line, Faded(0x40FFFFFFu));
		Add_Disc(shapes, hint_x, hint_y, radius * 0.42f, Faded(0x30FFFFFFu));
	}
	shapes.Render();

	Build_Labels();
	for (size_t i = 0; i < Labels.size(); ++i) {
		if (Labels[i].Renderer != nullptr && i < Buttons.size() && Button_Visible(Buttons[i])) {
			Labels[i].Renderer->Render();
		}
	}
}

// ----------------------------------------------------------------------------------------------
// The player's settings
// ----------------------------------------------------------------------------------------------

TouchControls::Settings TouchControls::Default_Settings()
{
	Settings settings;
	settings.LookSpeed = 50;
	settings.ButtonSize = 50;
	settings.Opacity = 100;
	settings.LeftHanded = false;
	return settings;
}

TouchControls::Settings TouchControls::Get_Settings()
{
	return Current_Settings();
}

void TouchControls::Set_Settings(const Settings &settings)
{
	Current_Settings();
	CurrentSettings.LookSpeed = Clamp_Setting(settings.LookSpeed);
	CurrentSettings.ButtonSize = Clamp_Setting(settings.ButtonSize);
	CurrentSettings.Opacity = Clamp_Setting(settings.Opacity);
	CurrentSettings.LeftHanded = settings.LeftHanded;
	++SettingsGeneration;
}

void TouchControls::Save_Settings()
{
	const Settings &settings = Current_Settings();
	RegistryClass registry(SettingsKey);
	if (registry.Is_Valid()) {
		registry.Set_Int("LookSpeed", settings.LookSpeed);
		registry.Set_Int("ButtonSize", settings.ButtonSize);
		registry.Set_Int("Opacity", settings.Opacity);
		registry.Set_Int("LeftHanded", settings.LeftHanded ? 1 : 0);
	}
}

void TouchControls::Set_Live_Command_Hook(bool (*hook)(const char *line))
{
	LiveCommandHook = hook;
}
