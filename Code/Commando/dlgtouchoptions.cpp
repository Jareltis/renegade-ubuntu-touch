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

// ubuntu-touch: Options -> Touch & Display, see dlgtouchoptions.h. The dialog itself is
// IDD_MENU_TOUCH_OPTIONS in chat.rc.

#include "dlgtouchoptions.h"

#include "ggcphone.h"
#include "resource.h"
#include "sliderctrl.h"
#include "touchcontrols.h"
#include "widestring.h"
#include "win.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>

namespace
{
	const int TouchSliderIds[] = { IDC_TOUCH_LOOK_SPEED_SLIDER, IDC_TOUCH_BUTTON_SIZE_SLIDER, IDC_TOUCH_OPACITY_SLIDER };
	const int AllSliderIds[] = {
		IDC_TOUCH_LOOK_SPEED_SLIDER, IDC_TOUCH_BUTTON_SIZE_SLIDER, IDC_TOUCH_OPACITY_SLIDER,
		IDC_TOUCH_TEXT_SIZE_SLIDER, IDC_TOUCH_RENDER_SCALE_SLIDER,
		IDC_TOUCH_FRAME_RATE_SLIDER, IDC_TOUCH_GPU_MODE_SLIDER };

	// Frame rate limit: 30 or 60, the slider's left or right half.
	int Frame_Rate_From_Slider(int pos)
	{
		return (pos < 50) ? 30 : 60;
	}

	int Slider_From_Frame_Rate(int rate)
	{
		return (rate <= 30) ? 0 : 100;
	}

	// GPU mode (ggcphone.h): Auto, Boost, Max at 0, 50, 100.
	int Gpu_Mode_From_Slider(int pos)
	{
		return std::max(0, std::min(2, static_cast<int>(std::lround(pos / 50.0))));
	}

	int Slider_From_Gpu_Mode(int mode)
	{
		return std::max(0, std::min(2, mode)) * 50;
	}

	const wchar_t *const GpuModeNames[] = { L"Auto", L"Boost", L"Max" };

	// Text size: 100 % .. 200 % in steps of 10; the slider runs 0..100.
	int Text_Percent_From_Slider(int pos)
	{
		return 100 + std::max(0, std::min(10, static_cast<int>(std::lround(pos / 10.0)))) * 10;
	}

	int Slider_From_Text_Scale(float scale)
	{
		return std::max(0, std::min(100, static_cast<int>(std::lround((scale - 1.0f) * 10.0f)) * 10));
	}

	// Render resolution: a few steps of the screen size; the slider runs 0..100 between them.
	const float RenderSteps[] = { 0.5f, 2.0f / 3.0f, 5.0f / 6.0f, 1.0f };
	const int RenderStepCount = static_cast<int>(sizeof(RenderSteps) / sizeof(RenderSteps[0]));

	int Render_Step_From_Slider(int pos)
	{
		const int step = static_cast<int>(std::lround(pos * (RenderStepCount - 1) / 100.0));
		return std::max(0, std::min(RenderStepCount - 1, step));
	}

	int Slider_From_Render_Scale(float scale)
	{
		int best = 0;
		for (int i = 1; i < RenderStepCount; ++i) {
			if (std::fabs(RenderSteps[i] - scale) < std::fabs(RenderSteps[best] - scale)) {
				best = i;
			}
		}
		return static_cast<int>(std::lround(best * 100.0 / (RenderStepCount - 1)));
	}

	SliderCtrlClass *Slider(DialogBaseClass *dialog, int id)
	{
		return static_cast<SliderCtrlClass *>(dialog->Get_Dlg_Item(id));
	}

	int Slider_Pos(DialogBaseClass *dialog, int id, int fallback)
	{
		SliderCtrlClass *slider = Slider(dialog, id);
		return (slider != NULL) ? slider->Get_Pos() : fallback;
	}

	// The game's picture size for a render scale: the screen's long side is its width.
	void Logical_Size(float scale, int &width, int &height)
	{
		int pw = 0;
		int ph = 0;
		SDL_Window *window = reinterpret_cast<SDL_Window *>(MainWindow);
		if (window == nullptr || !SDL_GetWindowSizeInPixels(window, &pw, &ph) || pw <= 0 || ph <= 0) {
			pw = 2340;
			ph = 1080;
		}
		width = static_cast<int>(std::lround(std::max(pw, ph) * scale));
		height = static_cast<int>(std::lround(std::min(pw, ph) * scale));
	}
}

TouchOptionsMenuClass::TouchOptionsMenuClass(void) :
	MenuDialogClass(IDD_MENU_TOUCH_OPTIONS)
{
}

void TouchOptionsMenuClass::On_Init_Dialog(void)
{
	for (const int id : AllSliderIds) {
		SliderCtrlClass *slider = Slider(this, id);
		if (slider != NULL) {
			slider->Set_Range(0, 100);
		}
	}
	Show_Settings(false);
	MenuDialogClass::On_Init_Dialog();
}

void TouchOptionsMenuClass::Show_Settings(bool defaults)
{
	const TouchControls::Settings touch = defaults ? TouchControls::Default_Settings() : TouchControls::Get_Settings();
	const GgcPhone::DisplaySettings display = defaults ? GgcPhone::Default_Display_Settings() : GgcPhone::Get_Display_Settings();
	const int positions[] = {
		touch.LookSpeed, touch.ButtonSize, touch.Opacity,
		Slider_From_Text_Scale(display.TextScale), Slider_From_Render_Scale(display.RenderScale),
		Slider_From_Frame_Rate(display.FrameRateLimit), Slider_From_Gpu_Mode(display.GpuMode) };
	for (int i = 0; i < static_cast<int>(sizeof(AllSliderIds) / sizeof(AllSliderIds[0])); ++i) {
		SliderCtrlClass *slider = Slider(this, AllSliderIds[i]);
		if (slider != NULL) {
			slider->Set_Pos(positions[i], false);
		}
	}
	Check_Dlg_Button(IDC_TOUCH_LEFT_HANDED_CHECK, touch.LeftHanded);
	Show_Values();
}

void TouchOptionsMenuClass::Show_Values(void)
{
	WideStringClass text;
	text.Format(L"%d %%", Text_Percent_From_Slider(Slider_Pos(this, IDC_TOUCH_TEXT_SIZE_SLIDER, 0)));
	Set_Dlg_Item_Text(IDC_TOUCH_TEXT_SIZE_VALUE, text);

	int width = 0;
	int height = 0;
	Logical_Size(RenderSteps[Render_Step_From_Slider(Slider_Pos(this, IDC_TOUCH_RENDER_SCALE_SLIDER, 0))], width, height);
	text.Format(L"%d x %d", width, height);
	Set_Dlg_Item_Text(IDC_TOUCH_RENDER_SCALE_VALUE, text);

	text.Format(L"%d fps", Frame_Rate_From_Slider(Slider_Pos(this, IDC_TOUCH_FRAME_RATE_SLIDER, 100)));
	Set_Dlg_Item_Text(IDC_TOUCH_FRAME_RATE_VALUE, text);
	text = GpuModeNames[Gpu_Mode_From_Slider(Slider_Pos(this, IDC_TOUCH_GPU_MODE_SLIDER, 50))];
	Set_Dlg_Item_Text(IDC_TOUCH_GPU_MODE_VALUE, text);
}

void TouchOptionsMenuClass::Show_Gpu_Status(void)
{
	// what the phone's kernel shows; each phone has its own range of steps
	GgcPhone::GpuStatus status;
	WideStringClass text;
	if (!GgcPhone::Read_Gpu_Status(status)) {
		text = L"GPU clock: this device does not show it";
	} else {
		text.Format(L"GPU now %d MHz (this phone: %d-%d MHz)", status.CurrentMHz, status.MinMHz, status.MaxMHz);
		WideStringClass part;
		if (status.LoadPercent >= 0) {
			part.Format(L", load %d %%", status.LoadPercent);
			text += part;
		}
		if (status.LimitMHz > 0 && status.LimitMHz < status.MaxMHz) {
			part.Format(L", held at %d MHz or less", status.LimitMHz);
			text += part;
		}
	}
	Set_Dlg_Item_Text(IDC_TOUCH_GPU_STATUS, text);
}

void TouchOptionsMenuClass::On_Frame_Update(void)
{
	MenuDialogClass::On_Frame_Update();
	const std::uint64_t now = SDL_GetTicks();
	if (LastGpuStatus == 0 || now - LastGpuStatus >= 500) {
		LastGpuStatus = now;
		Show_Gpu_Status();
	}
}

void TouchOptionsMenuClass::Apply_Frame_Rate_And_Gpu(void)
{
	// at once (not only when the dialog closes): the GPU line shows what a mode does
	GgcPhone::Set_Frame_Rate_And_Gpu(
		Frame_Rate_From_Slider(Slider_Pos(this, IDC_TOUCH_FRAME_RATE_SLIDER, 100)),
		Gpu_Mode_From_Slider(Slider_Pos(this, IDC_TOUCH_GPU_MODE_SLIDER, 50)));
}

void TouchOptionsMenuClass::Apply_Settings(void)
{
	TouchControls::Settings touch = TouchControls::Get_Settings();
	int *const values[] = { &touch.LookSpeed, &touch.ButtonSize, &touch.Opacity };
	for (int i = 0; i < 3; ++i) {
		*values[i] = Slider_Pos(this, TouchSliderIds[i], *values[i]);
	}
	touch.LeftHanded = Is_Dlg_Button_Checked(IDC_TOUCH_LEFT_HANDED_CHECK);
	TouchControls::Set_Settings(touch);

	GgcPhone::DisplaySettings display = GgcPhone::Get_Display_Settings();
	display.TextScale = Text_Percent_From_Slider(Slider_Pos(this, IDC_TOUCH_TEXT_SIZE_SLIDER, 0)) / 100.0f;
	display.RenderScale = RenderSteps[Render_Step_From_Slider(Slider_Pos(this, IDC_TOUCH_RENDER_SCALE_SLIDER, 0))];
	display.FrameRateLimit = Frame_Rate_From_Slider(Slider_Pos(this, IDC_TOUCH_FRAME_RATE_SLIDER, 100));
	display.GpuMode = Gpu_Mode_From_Slider(Slider_Pos(this, IDC_TOUCH_GPU_MODE_SLIDER, 50));
	GgcPhone::Set_Display_Settings(display);
}

void TouchOptionsMenuClass::On_SliderCtrl_Pos_Changed(SliderCtrlClass *slider_ctrl, int ctrl_id, int new_pos)
{
	if (ctrl_id == IDC_TOUCH_TEXT_SIZE_SLIDER || ctrl_id == IDC_TOUCH_RENDER_SCALE_SLIDER) {
		Show_Values();
	} else if (ctrl_id == IDC_TOUCH_FRAME_RATE_SLIDER || ctrl_id == IDC_TOUCH_GPU_MODE_SLIDER) {
		Show_Values();
		Apply_Frame_Rate_And_Gpu();
	}
	MenuDialogClass::On_SliderCtrl_Pos_Changed(slider_ctrl, ctrl_id, new_pos);
}

void TouchOptionsMenuClass::On_Command(int ctrl_id, int message_id, uint32_t param)
{
	if (ctrl_id == IDC_TOUCH_DEFAULTS_BUTTON) {
		Show_Settings(true);
		Apply_Frame_Rate_And_Gpu();
		return;
	}
	MenuDialogClass::On_Command(ctrl_id, message_id, param);
}

void TouchOptionsMenuClass::On_Destroy(void)
{
	// Back, Escape or leaving the menu: keep what the controls show. A new text size or render
	// resolution takes effect with the next frame (fonts reloaded, the game's resolution changed).
	Apply_Settings();
	TouchControls::Save_Settings();
	GgcPhone::Save_Display_Settings();
	MenuDialogClass::On_Destroy();
}
