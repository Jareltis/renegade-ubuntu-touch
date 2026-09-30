#include "gamefilesystem.h"
#include "registry.h"

namespace renegade_osdep {
namespace {
SDL_EMFS_Context *context = nullptr;
}

bool Initialize_Game_Files(const char *asset_root)
{
    SDL_EMFS_Config config;
    SDL_EMFS_InitConfig(&config);
    config.asset_root = asset_root && *asset_root ? asset_root : RENEGADE_ASSET_ROOT;
    config.organization = "Electronic Arts";
    config.application = "Renegade";
    config.chunk_size = 512 * 1024;
    config.memory_cache_chunks = 128; // 64 MiB shared across open/closed archives.
    config.prefetch_chunks = 1;
    SDL_EMFS_Context *created = SDL_EMFS_Create(&config);
    if (!created || !SDL_EMFS_WaitReady(created)) {
        SDL_EMFS_Destroy(created);
        return false;
    }
    context = created;
    RegistryClass::Load_Startup_Settings();
    return true;
}

void Shutdown_Game_Files()
{
    SDL_EMFS_Destroy(context);
    context = nullptr;
}

SDL_EMFS_Context *Game_File_Context()
{
    return context;
}

}
