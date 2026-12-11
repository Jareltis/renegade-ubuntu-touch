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

// ubuntu-touch: things a phone needs from the game's window loop (taken over from the Generals port):
//   - the display stays on while the game is in front (repowerd's keepDisplayOn on the system bus);
//   - the window keeps filling the screen (GGC_FULLSCREEN=1): Lomiri sometimes leaves its top panel
//     over a fullscreen app after rotating it (a 2340x1017 window on a 2340x1080 screen);
//   - the main and render threads stay on the fast CPU cores (ggccpuaffinity.h);
//   - a crash leaves a backtrace in the log (the phone has no debugger at hand).

#pragma once

struct SDL_Window;

namespace GgcPhone
{
	/// Call once per frame from the main thread.
	void Frame(SDL_Window *window);

	/// Ask the shell to keep the display on (true) or drop the request (false). Cheap when unchanged.
	void Keep_Display_On(bool keep_on);

	/// GGC_FULLSCREEN=1: the window should fill the screen.
	bool Wants_Fullscreen();

	/// On SIGSEGV, SIGBUS, SIGFPE, SIGILL and SIGABRT: write the signal and a backtrace to stderr (the
	/// log), then die as before. Frames of a stripped binary read "Renegade(+0xOFFSET)": symbolize them
	/// with addr2line -f -C -e <the unstripped binary> 0xOFFSET.
	void Install_Crash_Handler();

	/// What the game does for the GPU's clock at the end of each frame. Phones set the clock
	/// themselves (a governor in the kernel, with each phone's own range); an app cannot set it
	/// without root, but it changes what the governor sees.
	enum GpuModeEnum
	{
		GPU_AUTO = 0,   ///< nothing: the governor alone decides (least power)
		GPU_BOOST = 1,  ///< each frame goes to the GPU as soon as it is complete (glFlush)
		GPU_MAX = 2,    ///< the game waits for the GPU at the end of each frame (glFinish)
	};

	/// The player's display settings (Options -> Touch & Display), kept in the game's registry
	/// (Software\Westwood\Renegade\Phone). The run script's GGC_FONT_SCALE / GGC_RENDER_SCALE /
	/// GGC_FRAME_RATE / GGC_GPU_SYNC are the defaults. Only with the phone's touch controls
	/// (GGC_TOUCH_CONTROLS=1).
	struct DisplaySettings
	{
		float TextScale;    ///< small fonts made this much bigger, 1..2
		float RenderScale;  ///< the game renders at this fraction of the screen, 0.5..1
		int FrameRateLimit; ///< 30 or 60 frames per second (60: as many as the display shows)
		int GpuMode;        ///< GpuModeEnum
	};
	DisplaySettings Default_Display_Settings();
	DisplaySettings Get_Display_Settings();
	/// Takes effect with the next frame (fonts reloaded, resolution changed); Save_Display_Settings
	/// keeps it.
	void Set_Display_Settings(const DisplaySettings &settings);
	/// The frame rate limit and the GPU mode alone, at once (not saved).
	void Set_Frame_Rate_And_Gpu(int frame_rate, int gpu_mode);
	void Save_Display_Settings();
	/// Once at start, after the game files (and with them the registry) are ready, before the window.
	void Load_Display_Settings();

	/// The GPU's clock as the kernel shows it: MediaTek /proc/gpufreq, Qualcomm kgsl, or a devfreq
	/// device of the GPU. Read only. False when the device shows none of them.
	struct GpuStatus
	{
		int CurrentMHz = 0;
		int MinMHz = 0;       ///< the slowest and the fastest step of this GPU
		int MaxMHz = 0;
		int LimitMHz = 0;     ///< the fastest step allowed now (heat, power); MaxMHz without a limit
		int LoadPercent = -1; ///< -1: not shown
	};
	bool Read_Gpu_Status(GpuStatus &status);
}
