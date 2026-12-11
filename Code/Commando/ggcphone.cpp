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

// ubuntu-touch: see ggcphone.h.

#include "ggcphone.h"
#include "combat.h"
#include "consolefunction.h"
#include "ggccpuaffinity.h"
#include "pscene.h"
#include "registry.h"
#include "stylemgr.h"
#include "touchcontrols.h"
#include "ww3d.h"
#include "ww3d2/presentrotation.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#if defined(__linux__)
#include <dirent.h>
#include <dlfcn.h>
#include <limits.h>
#include <execinfo.h>
#include <signal.h>
#include <unistd.h>
#endif

namespace
{
	void Log_Gpu_Status(Uint64 now);   // below
}

namespace
{
#if defined(__linux__)
	// Phone shells blank the screen and suspend after a short idle time; a game that is only being
	// watched (cutscenes, briefings) must not be put to sleep. On Ubuntu Touch the power daemon
	// (repowerd) exposes com.canonical.Unity.Screen.keepDisplayOn on the system bus. A request lives as
	// long as our bus connection, i.e. as long as the process, and a game the user switched away from
	// is only stopped by the shell, not closed: it would keep the screen lit for good. So the request
	// is dropped when the window loses focus and made again when the focus returns. libdbus is loaded
	// at run time, so desktops without it (or without the service) simply skip this.
	// GGC_KEEP_SCREEN_ON=0 disables it.
	struct DBusErrorStorage { const char *name; const char *message; unsigned int bits; void *padding; char spare[32]; };
	typedef void (*DBusErrorFn)(void *);
	typedef void *(*DBusBusGetFn)(int, void *);
	typedef void *(*DBusNewCallFn)(const char *, const char *, const char *, const char *);
	typedef void *(*DBusSendBlockFn)(void *, void *, int, void *);
	typedef unsigned int (*DBusGetArgsFn)(void *, void *, int, ...);
	typedef unsigned int (*DBusAppendArgsFn)(void *, int, ...);
	typedef void (*DBusUnrefFn)(void *);

	struct ScreenKeeper
	{
		int state = 0;                  // 0 = not set up yet, 1 = ready, -1 = unavailable
		bool held = false;              // a keepDisplayOn request of ours is active
		int cookie = 0;                 // its id, for removeDisplayOnRequest
		void *connection = nullptr;     // shared system bus connection, open for the whole run
		DBusErrorFn errorInit = nullptr;
		DBusErrorFn errorFree = nullptr;
		DBusNewCallFn newCall = nullptr;
		DBusSendBlockFn sendBlock = nullptr;
		DBusGetArgsFn getArgs = nullptr;
		DBusAppendArgsFn appendArgs = nullptr;
		DBusUnrefFn messageUnref = nullptr;
	};
	ScreenKeeper s_screenKeeper;

	bool Screen_Keeper_Setup()
	{
		ScreenKeeper &keeper = s_screenKeeper;
		if (keeper.state != 0) {
			return keeper.state > 0;
		}
		keeper.state = -1;
		const char *flag = std::getenv("GGC_KEEP_SCREEN_ON");
		if (flag != nullptr && std::atoi(flag) == 0) {
			return false;
		}
		void *lib = dlopen("libdbus-1.so.3", RTLD_NOW | RTLD_LOCAL);
		if (lib == nullptr) {
			return false;
		}
		keeper.errorInit = (DBusErrorFn)dlsym(lib, "dbus_error_init");
		keeper.errorFree = (DBusErrorFn)dlsym(lib, "dbus_error_free");
		DBusBusGetFn busGet = (DBusBusGetFn)dlsym(lib, "dbus_bus_get");
		keeper.newCall = (DBusNewCallFn)dlsym(lib, "dbus_message_new_method_call");
		keeper.sendBlock = (DBusSendBlockFn)dlsym(lib, "dbus_connection_send_with_reply_and_block");
		keeper.getArgs = (DBusGetArgsFn)dlsym(lib, "dbus_message_get_args");
		keeper.appendArgs = (DBusAppendArgsFn)dlsym(lib, "dbus_message_append_args");
		keeper.messageUnref = (DBusUnrefFn)dlsym(lib, "dbus_message_unref");
		if (!keeper.errorInit || !keeper.errorFree || !busGet || !keeper.newCall || !keeper.sendBlock
			|| !keeper.getArgs || !keeper.appendArgs || !keeper.messageUnref) {
			return false;
		}
		DBusErrorStorage error;
		keeper.errorInit(&error);
		keeper.connection = busGet(1 /* DBUS_BUS_SYSTEM */, &error);
		keeper.errorFree(&error);
		if (keeper.connection == nullptr) {
			return false;
		}
		keeper.state = 1;
		return true;
	}
#endif

	// While the game runs fullscreen and the window does not fill the display, ask for fullscreen
	// again, a few times, some time apart. Desktops already fill it.
	void Maintain_Fullscreen(SDL_Window *window)
	{
		static int attempts = 0;       // since the window last filled the display
		static int total_attempts = 0; // for the whole run: a shell that never grants it is left alone
		static Uint64 next_check = 0;
		const int max_attempts = 4;
		const int max_total_attempts = 16;
		if (window == nullptr || !GgcPhone::Wants_Fullscreen() || total_attempts >= max_total_attempts) {
			return;
		}
		const Uint64 now = SDL_GetTicks();
		// Only while the game is in front: a shell shows its panel over an app that is not focused
		// (another app starting, the app switcher), and asking then only uses up the attempts. Coming
		// back to the front starts a new round. Systems that never report focus are not held back.
		static bool ever_focused = false;
		static bool was_focused = false;
		const bool focused = (SDL_GetWindowFlags(window) & SDL_WINDOW_INPUT_FOCUS) != 0;
		if (focused && !was_focused) {
			ever_focused = true;
			attempts = 0;
			next_check = now + 1500;
		}
		was_focused = focused;
		if ((ever_focused && !focused) || now < next_check) {
			return;
		}
		next_check = now + 1500;
		int w = 0;
		int h = 0;
		SDL_GetWindowSize(window, &w, &h);
		SDL_Rect bounds;
		if (w <= 0 || h <= 0 || !SDL_GetDisplayBounds(SDL_GetDisplayForWindow(window), &bounds) || bounds.w <= 0 || bounds.h <= 0) {
			return;
		}
		// Compare long and short sides: the shell may present the window rotated relative to the output.
		const int window_long = (w > h) ? w : h;
		const int window_short = (w > h) ? h : w;
		const int display_long = (bounds.w > bounds.h) ? bounds.w : bounds.h;
		const int display_short = (bounds.w > bounds.h) ? bounds.h : bounds.w;
		if (window_long >= display_long && window_short >= display_short) {
			attempts = 0;
			return;
		}
		if (attempts >= max_attempts) {
			return;
		}
		++attempts;
		++total_attempts;
		std::fprintf(stderr, "[ggc] %llu ms: window %dx%d does not fill the %dx%d display: requesting fullscreen again (%d/%d)\n",
			static_cast<unsigned long long>(now), w, h, bounds.w, bounds.h, attempts, max_attempts);
		SDL_SetWindowFullscreen(window, false);
		SDL_SetWindowFullscreen(window, true);
	}
}

bool GgcPhone::Wants_Fullscreen()
{
	static int wants = -1;
	if (wants < 0) {
		const char *value = std::getenv("GGC_FULLSCREEN");
		wants = (value != nullptr && std::atoi(value) != 0) ? 1 : 0;
	}
	return wants != 0;
}

void GgcPhone::Keep_Display_On(bool keep_on)
{
#if defined(__linux__)
	ScreenKeeper &keeper = s_screenKeeper;
	if (!Screen_Keeper_Setup() || keep_on == keeper.held) {
		return;
	}
	void *call = keeper.newCall("com.canonical.Unity.Screen", "/com/canonical/Unity/Screen",
		"com.canonical.Unity.Screen", keep_on ? "keepDisplayOn" : "removeDisplayOnRequest");
	if (call == nullptr) {
		return;
	}
	if (!keep_on) {
		int cookie = keeper.cookie;
		if (!keeper.appendArgs(call, 'i' /* DBUS_TYPE_INT32 */, &cookie, 0 /* DBUS_TYPE_INVALID */)) {
			keeper.messageUnref(call);
			return;
		}
	}
	DBusErrorStorage error;
	keeper.errorInit(&error);
	void *reply = keeper.sendBlock(keeper.connection, call, 1500, &error);
	keeper.messageUnref(call);
	if (reply == nullptr) {
		keeper.errorFree(&error);
		if (keep_on) {
			keeper.state = -1; // no such service here (a desktop): do not ask again
		} else {
			keeper.held = false; // whatever the service made of it, this id is not ours to drop twice
		}
		return;
	}
	if (keep_on) {
		int cookie = 0;
		keeper.getArgs(reply, &error, 'i' /* DBUS_TYPE_INT32 */, &cookie, 0 /* DBUS_TYPE_INVALID */);
		keeper.cookie = cookie;
	}
	keeper.held = keep_on;
	keeper.messageUnref(reply);
	keeper.errorFree(&error);
	std::fprintf(stderr, "[ggc] display: %s (request %d)\n",
		keep_on ? "kept on while the game is in front" : "allowed to turn off again", keeper.cookie);
#else
	(void)keep_on;
#endif
}

void GgcPhone::Frame(SDL_Window *window)
{
	if (window == nullptr) {
		return;
	}
	// The display stays on only while the game is in front (a phone app in the background is
	// suspended by the shell, but its bus connection and with it the request would live on).
	const bool focused = (SDL_GetWindowFlags(window) & SDL_WINDOW_INPUT_FOCUS) != 0;
	static Uint64 focus_since = 0;
	static bool was_focused = false;
	const Uint64 now = SDL_GetTicks();
	if (focused != was_focused) {
		std::fprintf(stderr, "[ggc] %llu ms: window %s the front\n", static_cast<unsigned long long>(now),
			focused ? "came to" : "left");
		focus_since = now;
		was_focused = focused;
	}
	// Dropped at once when the game leaves the front: the shell suspends a background app within a
	// moment, before a delayed drop would run, and the request would then keep the display on while
	// the player uses other apps. Asked for again after a short delay: the focus flickers while the
	// shell brings the window in.
	if (!focused) {
		Keep_Display_On(false);
	} else if (now - focus_since > 500) {
		Keep_Display_On(true);
	}
	Maintain_Fullscreen(window);
	GgcCpuAffinity::Update();
	Log_Gpu_Status(now);
}

// ------------------------------------------------------------------------------------------------
// Crash handler
// ------------------------------------------------------------------------------------------------

namespace
{
	// Only async-signal-safe calls in here: write(), backtrace_symbols_fd(), raise().
	void Crash_Write(const char *text)
	{
		size_t length = 0;
		while (text[length] != '\0') {
			++length;
		}
		while (length > 0) {
			const ssize_t written = write(STDERR_FILENO, text, length);
			if (written <= 0) {
				return;
			}
			text += written;
			length -= static_cast<size_t>(written);
		}
	}

	void Crash_Write_Hex(uintptr_t value)
	{
		char buffer[2 + sizeof(uintptr_t) * 2 + 1];
		buffer[0] = '0';
		buffer[1] = 'x';
		for (size_t i = 0; i < sizeof(uintptr_t) * 2; ++i) {
			const unsigned digit = static_cast<unsigned>((value >> ((sizeof(uintptr_t) * 2 - 1 - i) * 4)) & 0xFu);
			buffer[2 + i] = static_cast<char>(digit < 10 ? '0' + digit : 'a' + digit - 10);
		}
		buffer[sizeof(buffer) - 1] = '\0';
		Crash_Write(buffer);
	}

	const char *Signal_Name(int signal_number)
	{
		switch (signal_number) {
			case SIGSEGV: return "SIGSEGV";
			case SIGBUS: return "SIGBUS";
			case SIGFPE: return "SIGFPE";
			case SIGILL: return "SIGILL";
			case SIGABRT: return "SIGABRT";
			default: return "signal";
		}
	}

	void Crash_Handler(int signal_number, siginfo_t *info, void *)
	{
		Crash_Write("\n[ggc] crash: ");
		Crash_Write(Signal_Name(signal_number));
		Crash_Write(" at address ");
		Crash_Write_Hex(reinterpret_cast<uintptr_t>(info != nullptr ? info->si_addr : nullptr));
		Crash_Write("\n[ggc] backtrace (addr2line -f -C -e <unstripped Renegade> <+offset>):\n");
		void *frames[64];
		const int count = backtrace(frames, 64);
		backtrace_symbols_fd(frames, count, STDERR_FILENO);
		Crash_Write("[ggc] end of backtrace\n");
		// SA_RESETHAND put the default action back: die of the same signal (exit status, core).
		raise(signal_number);
	}
}

void GgcPhone::Install_Crash_Handler()
{
	// Its own stack, so that a stack overflow still gets reported (main thread).
	static char alternate_stack[64 * 1024];
	stack_t stack = {};
	stack.ss_sp = alternate_stack;
	stack.ss_size = sizeof(alternate_stack);
	sigaltstack(&stack, nullptr);

	struct sigaction action = {};
	action.sa_sigaction = Crash_Handler;
	action.sa_flags = SA_SIGINFO | SA_RESETHAND | SA_ONSTACK;
	sigemptyset(&action.sa_mask);
	const int signals[] = { SIGSEGV, SIGBUS, SIGFPE, SIGILL, SIGABRT };
	for (const int signal_number : signals) {
		sigaction(signal_number, &action, nullptr);
	}
	// backtrace() loads the unwinder on its first call; that must not first happen inside the handler.
	void *frame[1];
	backtrace(frame, 1);
}

// ------------------------------------------------------------------------------------------------
// Display settings: text size, render resolution, frame rate limit, GPU mode
// ------------------------------------------------------------------------------------------------

void Bgfx_Set_Diag_Flags(unsigned flags);   // bgfxrenderer.cpp (ubuntu-touch)

namespace bgfx { namespace gl
{
	// glcontext_egl.cpp (ubuntu-touch, GGC_PRESENT_THREAD): the window's picture as presented
	bool ggcRequestWindowShot(const char *path);
} }

namespace bgfx
{
	// bgfx.cpp (ubuntu-touch): what the render thread does at the end of each frame: 0 nothing,
	// 1 glFinish, 3 glFlush; it reads the mode anew every frame
	void ggcSetGpuSyncMode(int mode);
	// the window presented by a thread of its own (GGC_PRESENT_THREAD) or by the render thread; the
	// render thread switches between frames
	void ggcSetPresentThread(bool on);
	bool ggcPresentThreadWanted();
}

namespace
{
	const char *const DisplaySettingsKey = "Software\\Westwood\\Renegade\\Phone";

	int FrameRateLimit = 60;
	int GpuMode = GgcPhone::GPU_BOOST;

	float Clamp_Text_Scale(float scale)
	{
		return (scale < 1.0f) ? 1.0f : ((scale > 2.0f) ? 2.0f : scale);
	}

	float Clamp_Render_Scale(float scale)
	{
		return (scale < 0.5f) ? 0.5f : ((scale > 1.0f) ? 1.0f : scale);
	}

	int Clamp_Frame_Rate(int rate)
	{
		return (rate > 0 && rate <= 30) ? 30 : 60;
	}

	int Clamp_Gpu_Mode(int mode)
	{
		return (mode < GgcPhone::GPU_AUTO) ? GgcPhone::GPU_AUTO : ((mode > GgcPhone::GPU_MAX) ? GgcPhone::GPU_MAX : mode);
	}

	const char *Gpu_Mode_Name(int mode)
	{
		return (mode == GgcPhone::GPU_AUTO) ? "auto" : ((mode == GgcPhone::GPU_MAX) ? "max" : "boost");
	}

	// GGC_TOUCH_LIVE test feed: "perf <30|60> <auto|boost|max>" (for measurements; not saved),
	// "diag <flags>" (GPU cost experiments, bgfxrenderer.cpp), "present <0|1>" (the present thread off
	// or on), "shadows <0|1>" (the renderer's shadow maps, as the game's setting does it, not saved) and
	// "retex" (every texture let go, so that each is loaded again at its next use, as after a change of
	// the texture settings: a test of the stand-ins for textures still loading) and "console <command>"
	// (the game's console command, e.g. "mission success": the campaign goes on to the next mission)
	bool Live_Command(const char *line)
	{
		if (std::strncmp(line, "winshot ", 8) == 0) {
			const bool requested = bgfx::gl::ggcRequestWindowShot(line + 8);
			std::fprintf(stderr, "[ggc] live: window shot %s\n", requested ? "requested" : "impossible (no present thread)");
			return true;
		}
		if (std::strncmp(line, "present ", 8) == 0) {
			bgfx::ggcSetPresentThread(std::atoi(line + 8) != 0);
			std::fprintf(stderr, "[ggc] live: present thread %s\n", bgfx::ggcPresentThreadWanted() ? "on" : "off");
			return true;
		}
		if (std::strncmp(line, "shadows ", 8) == 0) {
			const bool enabled = std::atoi(line + 8) != 0;
			if (COMBAT_SCENE != nullptr) {
				COMBAT_SCENE->Set_Shadows_Enabled(enabled);
			}
			std::fprintf(stderr, "[ggc] live: shadows %s%s\n", enabled ? "on" : "off",
				(COMBAT_SCENE != nullptr) ? "" : " (no scene yet: ignored)");
			return true;
		}
		if (std::strcmp(line, "retex") == 0) {
			WW3D::_Invalidate_Textures();
			std::fprintf(stderr, "[ggc] live: all textures let go (frame %u)\n", WW3D::Get_Frame_Count());
			return true;
		}
		if (std::strncmp(line, "console ", 8) == 0) {
			// the game's console command, e.g. "mission success" to go on to the next campaign mission
			std::fprintf(stderr, "[ggc] live: console command '%s'\n", line + 8);
			ConsoleFunctionManager::Parse_Input(line + 8);
			return true;
		}
		if (std::strncmp(line, "diag ", 5) == 0) {
			const unsigned flags = static_cast<unsigned>(std::strtoul(line + 5, nullptr, 0));
			Bgfx_Set_Diag_Flags(flags);
			std::fprintf(stderr, "[ggc] live: renderer diagnostic flags %u\n", flags);
			return true;
		}
		if (std::strncmp(line, "perf ", 5) != 0) {
			return false;
		}
		int rate = FrameRateLimit;
		char mode[16] = { 0 };
		std::sscanf(line + 5, "%d %15s", &rate, mode);
		int gpu = GpuMode;
		for (int candidate = GgcPhone::GPU_AUTO; candidate <= GgcPhone::GPU_MAX; ++candidate) {
			if (std::strcmp(mode, Gpu_Mode_Name(candidate)) == 0) {
				gpu = candidate;
			}
		}
		GgcPhone::Set_Frame_Rate_And_Gpu(rate, gpu);
		std::fprintf(stderr, "[ggc] live: frame rate limit %d, GPU mode %s\n", FrameRateLimit, Gpu_Mode_Name(GpuMode));
		return true;
	}
}

GgcPhone::DisplaySettings GgcPhone::Default_Display_Settings()
{
	DisplaySettings settings;
	settings.TextScale = Clamp_Text_Scale(StyleMgrClass::Get_Default_Phone_Font_Scale());
	settings.RenderScale = Clamp_Render_Scale(GgcPresentRotation::DefaultScale());
	// the run script's GGC_FRAME_RATE (30 or 60) and GGC_GPU_SYNC (bgfx's mode: 0 auto, 1 max, 3 boost)
	const char *rate = std::getenv("GGC_FRAME_RATE");
	settings.FrameRateLimit = Clamp_Frame_Rate((rate != nullptr) ? std::atoi(rate) : 60);
	const char *sync = std::getenv("GGC_GPU_SYNC");
	const int sync_mode = (sync != nullptr) ? std::atoi(sync) : 3;
	settings.GpuMode = (sync_mode == 0) ? GPU_AUTO : ((sync_mode == 1) ? GPU_MAX : GPU_BOOST);
	return settings;
}

GgcPhone::DisplaySettings GgcPhone::Get_Display_Settings()
{
	DisplaySettings settings;
	settings.TextScale = StyleMgrClass::Get_Phone_Font_Scale();
	settings.RenderScale = GgcPresentRotation::Scale();
	settings.FrameRateLimit = FrameRateLimit;
	settings.GpuMode = GpuMode;
	return settings;
}

void GgcPhone::Set_Display_Settings(const DisplaySettings &settings)
{
	if (!TouchControls::Is_Enabled()) {
		return;
	}
	StyleMgrClass::Set_Phone_Font_Scale(Clamp_Text_Scale(settings.TextScale));
	GgcPresentRotation::SetScale(Clamp_Render_Scale(settings.RenderScale));
	Set_Frame_Rate_And_Gpu(settings.FrameRateLimit, settings.GpuMode);
}

void GgcPhone::Set_Frame_Rate_And_Gpu(int frame_rate, int gpu_mode)
{
	FrameRateLimit = Clamp_Frame_Rate(frame_rate);
	GpuMode = Clamp_Gpu_Mode(gpu_mode);
	// SDL's main loop runs SDL_AppIterate, one frame of the game, at most this often ("0": as often as
	// the display takes frames); the render thread follows the main thread
	SDL_SetHint(SDL_HINT_MAIN_CALLBACK_RATE, (FrameRateLimit == 30) ? "30" : "0");
	bgfx::ggcSetGpuSyncMode((GpuMode == GPU_AUTO) ? 0 : ((GpuMode == GPU_MAX) ? 1 : 3));
}

void GgcPhone::Save_Display_Settings()
{
	if (!TouchControls::Is_Enabled()) {
		return;
	}
	const DisplaySettings settings = Get_Display_Settings();
	RegistryClass registry(DisplaySettingsKey);
	if (registry.Is_Valid()) {
		// whole percent and per mille: the INI keeps integers
		registry.Set_Int("TextScalePercent", static_cast<int>(std::lround(settings.TextScale * 100.0f)));
		registry.Set_Int("RenderScalePermille", static_cast<int>(std::lround(settings.RenderScale * 1000.0f)));
		registry.Set_Int("FrameRateLimit", settings.FrameRateLimit);
		registry.Set_Int("GpuMode", settings.GpuMode);
	}
}

void GgcPhone::Load_Display_Settings()
{
	if (!TouchControls::Is_Enabled()) {
		return;
	}
	TouchControls::Set_Live_Command_Hook(&Live_Command);
	// the run script's values unless the player saved their own; applied in any case (the frame rate
	// limit and the GPU mode have no other place where the defaults would be set)
	DisplaySettings settings = Default_Display_Settings();
	if (RegistryClass::Exists(DisplaySettingsKey)) {
		RegistryClass registry(DisplaySettingsKey, false);
		if (registry.Is_Valid()) {
			settings.TextScale = registry.Get_Int("TextScalePercent", static_cast<int>(std::lround(settings.TextScale * 100.0f))) / 100.0f;
			settings.RenderScale = registry.Get_Int("RenderScalePermille", static_cast<int>(std::lround(settings.RenderScale * 1000.0f))) / 1000.0f;
			settings.FrameRateLimit = registry.Get_Int("FrameRateLimit", settings.FrameRateLimit);
			settings.GpuMode = registry.Get_Int("GpuMode", settings.GpuMode);
		}
	}
	Set_Display_Settings(settings);
	std::fprintf(stderr, "[ggc] display settings: text %.2f, render scale %.3f, frame rate limit %d, GPU mode %s\n",
		StyleMgrClass::Get_Phone_Font_Scale(), GgcPresentRotation::Scale(), FrameRateLimit, Gpu_Mode_Name(GpuMode));
}

// ------------------------------------------------------------------------------------------------
// GPU clock, read only (setting it needs root on these phones)
// ------------------------------------------------------------------------------------------------

namespace
{
#if defined(__linux__)
	bool Read_Text_File(const std::string &path, std::string &text)
	{
		FILE *file = std::fopen(path.c_str(), "r");
		if (file == nullptr) {
			return false;
		}
		char buffer[16384];
		const size_t count = std::fread(buffer, 1, sizeof(buffer) - 1, file);
		std::fclose(file);
		text.assign(buffer, count);
		return count > 0;
	}

	// the integer after `key` and an optional '=' or ':' ("g_cur_opp_freq = 806000"), or `fallback`
	long Number_After(const std::string &text, const char *key, long fallback)
	{
		const size_t pos = text.find(key);
		if (pos == std::string::npos) {
			return fallback;
		}
		const char *p = text.c_str() + pos + std::strlen(key);
		while (*p == ' ' || *p == '\t' || *p == '=' || *p == ':') {
			++p;
		}
		char *end = nullptr;
		const long value = std::strtol(p, &end, 10);
		return (end != p) ? value : fallback;
	}

	// every integer in a text ("270000000 350000000 ...", "45@600000000Hz")
	std::vector<long> Numbers(const std::string &text)
	{
		std::vector<long> numbers;
		const char *p = text.c_str();
		while (*p != '\0') {
			char *end = nullptr;
			const long value = std::strtol(p, &end, 10);
			if (end == p) {
				++p;
			} else {
				numbers.push_back(value);
				p = end;
			}
		}
		return numbers;
	}

	void Set_Range(GgcPhone::GpuStatus &status, const std::vector<long> &steps, long divisor)
	{
		if (steps.empty()) {
			status.MinMHz = status.MaxMHz = status.CurrentMHz;
		} else {
			status.MinMHz = static_cast<int>(*std::min_element(steps.begin(), steps.end()) / divisor);
			status.MaxMHz = static_cast<int>(*std::max_element(steps.begin(), steps.end()) / divisor);
		}
		status.LimitMHz = status.MaxMHz;
	}

	// MediaTek: /proc/gpufreq, kHz; the steps fastest first, the GED driver's load in the same report
	bool Read_MediaTek_Gpu(GgcPhone::GpuStatus &status)
	{
		std::string table;
		std::string state;
		if (!Read_Text_File("/proc/gpufreq/gpufreq_opp_dump", table) || !Read_Text_File("/proc/gpufreq/gpufreq_var_dump", state)) {
			return false;
		}
		std::vector<long> steps;   // "[00] freq = 806000, volt = ..."
		for (size_t pos = table.find("] freq = "); pos != std::string::npos; pos = table.find("] freq = ", pos + 1)) {
			steps.push_back(std::strtol(table.c_str() + pos + 9, nullptr, 10));
		}
		const long current = Number_After(state, "g_cur_opp_freq", 0);
		if (steps.empty() || current <= 0) {
			return false;
		}
		status.CurrentMHz = static_cast<int>(current / 1000);
		Set_Range(status, steps, 1000);
		// a heat or power limit keeps the clock at or below this step
		const long limited = Number_After(state, "g_max_limited_idx", 0);
		if (limited > 0 && limited < static_cast<long>(steps.size())) {
			status.LimitMHz = static_cast<int>(steps[limited] / 1000);
		}
		status.LoadPercent = static_cast<int>(Number_After(state, "gpu_loading", -1));
		return true;
	}

	// Qualcomm Adreno: kgsl, Hz (the step table in MHz)
	bool Read_Kgsl_Gpu(GgcPhone::GpuStatus &status)
	{
		const std::string base = "/sys/class/kgsl/kgsl-3d0/";
		std::string text;
		if (!Read_Text_File(base + "gpuclk", text)) {
			return false;
		}
		const long current = std::strtol(text.c_str(), nullptr, 10);
		if (current <= 0) {
			return false;
		}
		status.CurrentMHz = static_cast<int>(current / 1000000);
		Set_Range(status, Read_Text_File(base + "freq_table_mhz", text) ? Numbers(text) : std::vector<long>(), 1);
		if (Read_Text_File(base + "max_gpuclk", text)) {
			const long limit = std::strtol(text.c_str(), nullptr, 10) / 1000000;
			if (limit > 0 && limit < status.MaxMHz) {
				status.LimitMHz = static_cast<int>(limit);
			}
		}
		if (Read_Text_File(base + "gpu_busy_percentage", text)) {
			status.LoadPercent = static_cast<int>(std::strtol(text.c_str(), nullptr, 10));
		}
		return true;
	}

	// other GPUs: a devfreq device whose path names the GPU, Hz
	bool Read_Devfreq_Gpu(GgcPhone::GpuStatus &status)
	{
		DIR *dir = opendir("/sys/class/devfreq");
		if (dir == nullptr) {
			return false;
		}
		bool found = false;
		while (!found) {
			const dirent *entry = readdir(dir);
			if (entry == nullptr) {
				break;
			}
			if (entry->d_name[0] == '.') {
				continue;
			}
			const std::string base = std::string("/sys/class/devfreq/") + entry->d_name;
			char real[PATH_MAX];
			if (realpath(base.c_str(), real) == nullptr) {
				continue;
			}
			std::string where(real);
			std::transform(where.begin(), where.end(), where.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
			const char *const gpu_names[] = { "gpu", "mali", "kgsl", "g3d", "pvr", "sgx" };
			bool is_gpu = false;
			for (const char *name : gpu_names) {
				is_gpu = is_gpu || where.find(name) != std::string::npos;
			}
			std::string text;
			if (!is_gpu || !Read_Text_File(base + "/cur_freq", text)) {
				continue;
			}
			const long current = std::strtol(text.c_str(), nullptr, 10);
			if (current <= 0) {
				continue;
			}
			status.CurrentMHz = static_cast<int>(current / 1000000);
			Set_Range(status, Read_Text_File(base + "/available_frequencies", text) ? Numbers(text) : std::vector<long>(), 1000000);
			if (Read_Text_File(base + "/max_freq", text)) {
				const long limit = std::strtol(text.c_str(), nullptr, 10) / 1000000;
				if (limit > 0 && limit < status.MaxMHz) {
					status.LimitMHz = static_cast<int>(limit);
				}
			}
			if (Read_Text_File(base + "/load", text)) {
				const std::vector<long> load = Numbers(text);   // "45@600000000Hz" on some kernels
				if (!load.empty() && load[0] >= 0 && load[0] <= 100) {
					status.LoadPercent = static_cast<int>(load[0]);
				}
			}
			found = true;
		}
		closedir(dir);
		return found;
	}
#endif

	// GGC_BGFX_PROFILE: the GPU's clock in the log every two seconds (main thread)
	void Log_Gpu_Status(Uint64 now)
	{
		static const bool enabled = std::getenv("GGC_BGFX_PROFILE") != nullptr;
		static Uint64 last = 0;
		if (!enabled || now - last < 2000) {
			return;
		}
		last = now;
		GgcPhone::GpuStatus status;
		if (GgcPhone::Read_Gpu_Status(status)) {
			std::fprintf(stderr, "[gpu] %d MHz (%d-%d, limit %d), load %d %%; frame rate limit %d, GPU mode %s\n",
				status.CurrentMHz, status.MinMHz, status.MaxMHz, status.LimitMHz, status.LoadPercent,
				FrameRateLimit, Gpu_Mode_Name(GpuMode));
		}
	}
}

bool GgcPhone::Read_Gpu_Status(GpuStatus &status)
{
	status = GpuStatus();
#if defined(__linux__)
	return Read_MediaTek_Gpu(status) || Read_Kgsl_Gpu(status) || Read_Devfreq_Gpu(status);
#else
	return false;
#endif
}
