# Playing against a phone from a Windows PC (WSL2)

The port can also run on a Windows PC inside WSL2, which gives a PC opponent for LAN games against a
phone. Tested in both directions: the PC hosting a game the phone joins, and the other way round.

1. Build the port for x86-64 Linux inside WSL (Ubuntu 24.04), from the same source revision as the
   phone build. Packages: `build-essential cmake ninja-build pkg-config python3 libwayland-dev
   libxkbcommon-dev wayland-protocols libegl-dev libgles-dev libpulse-dev libasound2-dev`. Then, in the
   repository root:

   ```sh
   cmake -S . -B build/linux64 -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo \
     -DRENEGADE_STAGE_ASSETS=OFF -DRENEGADE_BGFX_GLES=ON \
     -DSDL_X11=OFF -DSDL_WAYLAND=ON -DSDL_KMSDRM=OFF -DSDL_VULKAN=OFF -DSDL_OPENGL=OFF -DSDL_OPENGLES=ON \
     -DSDL_PULSEAUDIO=ON -DSDL_PIPEWIRE=OFF -DSDL_ALSA=ON -DSDL_JACK=OFF -DSDL_SNDIO=OFF \
     -DBGFX_WITH_WAYLAND=ON
   cmake --build build/linux64 --target Commando
   ```

2. Give WSL the PC's own network addresses: create `%UserProfile%\.wslconfig` with

   ```
   [wsl2]
   networkingMode=mirrored
   ```

   and restart WSL (`wsl --shutdown`).
3. Allow the game's LAN traffic into WSL: run `firewall-rule.ps1` in PowerShell as administrator.
4. Start the game: `GGC_BUILD=<build directory> GGC_DATA=<your copy of the game> ./play.sh`.
   `Renegade-PC.cmd` shows how to start it from Windows with a double click.

Under WSL the lobby also sends its announcements directly to the players it has heard from, because
broadcasts sent from inside WSL do not reach the network (`GGC_LAN_UNICAST`, see the main README).
