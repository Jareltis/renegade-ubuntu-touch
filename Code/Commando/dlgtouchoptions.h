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

// ubuntu-touch: Options -> Touch & Display, the player's settings of the on-screen controls
// (touchcontrols.h: look speed, button size, button opacity, left-handed layout) and of the phone's
// display (ggcphone.h: text size, render resolution, frame rate limit, GPU mode), with the GPU's clock
// as the phone shows it.

#pragma once

#include <cstdint>

#include "menudialog.h"

class TouchOptionsMenuClass : public MenuDialogClass
{
public:
	TouchOptionsMenuClass(void);

	void On_Init_Dialog(void) override;
	void On_Command(int ctrl_id, int message_id, uint32_t param) override;
	void On_Destroy(void) override;
	void On_SliderCtrl_Pos_Changed(SliderCtrlClass *slider_ctrl, int ctrl_id, int new_pos) override;
	void On_Frame_Update(void) override;

private:
	void Show_Settings(bool defaults);
	void Apply_Settings(void);
	void Apply_Frame_Rate_And_Gpu(void);
	void Show_Values(void);
	void Show_Gpu_Status(void);

	std::uint64_t LastGpuStatus = 0;
};
