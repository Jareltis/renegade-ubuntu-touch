#pragma once

#include <SDL_emfs/SDL_emfs_sync.h>

namespace renegade_osdep {

bool Initialize_Game_Files(const char *asset_root);
void Shutdown_Game_Files();
SDL_EMFS_Context *Game_File_Context();

}
