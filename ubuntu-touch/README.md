# Command & Conquer: Renegade on Ubuntu Touch (unofficial port)

A port of the first-person shooter *Command & Conquer: Renegade* (2002) to phones running Ubuntu
Touch. It is built from the source code that Electronic Arts released under the GPL in 2025, through
the project [lousyphreak/CnC_Renegade](https://github.com/lousyphreak/CnC_Renegade) (SDL3, the bgfx
renderer and SDL_mixer; Linux and browser builds). The port starts from commit `9ceee78` of that
project; its Git history is part of this repository, followed by one commit that puts the contents of
its submodules (SDL, SDL_mixer, bgfx, stb, SDL_emfs) into the repository and one commit with the port.

**This repository contains no game data.** To play you need your own copy of the game (for example
the Steam version); the port reads its data files.

> Not affiliated with or endorsed by Electronic Arts. "Command & Conquer" is a trademark of
> Electronic Arts Inc. This is a modified version of the program released by EA.

Русская версия: [README.ru.md](README.ru.md).

## Status

- Tested on a Xiaomi Redmi Note 8 Pro (Mali-G76 GPU) with Ubuntu Touch 24.04-1.6, with the game data
  of the Steam release (version 1.037, English).
- Tested: menus, the tutorial, the campaign (all twelve missions load one after another; fights in
  the first ten without a crash; it was not played through to the end), saving and loading, LAN play
  against a PC in both directions (see below), the on-screen keyboard, switching apps and back,
  locking the screen with the power button.
- Performance at the default render resolution (2/3 of the screen) without shadows: 56-60 frames per
  second at the start of most campaign missions; the start of mission 4 runs at 19-36 (depending on
  where the camera looks) and the start of mission 12 at about 30; the GDI barracks of the
  multiplayer practice map at about 56.

## What the port adds

- **OpenGL ES 3 rendering** (bgfx) on Wayland. The game renders at a fraction of the screen
  resolution (2/3 by default) and is stretched to the full screen; if the phone shell hands the game
  a portrait window, the picture is rotated in a final pass.
- **Made for a phone GPU:** the window is presented from a thread of its own (on Ubuntu Touch,
  libhybris' `eglSwapBuffers` waits for the GPU, which otherwise keeps the CPU and the GPU from
  working at the same time); surfaces that receive no shadows are lit per vertex, as the original
  Direct3D 8 renderer did; opaque materials use shaders without `discard`, and the alpha test runs
  first.
- **Touch controls:**

  | Where | Touch |
  |---|---|
  | menus | tap = click, two fingers scroll lists; a tap skips a movie |
  | left half in combat | floating stick: a light push walks, a strong one runs |
  | right half in combat | swipe to look around |
  | buttons | FIRE (slide the finger to aim), ALT (secondary fire), RELOAD, CROUCH (toggle), JUMP, USE, <WPN and WPN>; ZOOM+ / ZOOM- appear in the sniper scope |
  | top row | MAP, OBJ (objectives), VIEW (first/third person), MENU; in multiplayer also CHAT, TEAM (team chat) and SCORE |

  The buttons press the keys assigned in the game's own key settings.
- **The phone's on-screen keyboard** for the game's text fields (player name in the LAN lobby, save
  names, game name, password) and the chat line (CHAT / TEAM open it with the keyboard, Enter sends).
  The game talks to the Maliit input method server directly, because Lomiri offers ordinary Wayland
  applications no text input protocol; the picture moves up while the keyboard covers the field.
- **Options -> Touch & Display:** look speed, button size, button opacity, left-handed layout (stick on
  the right), text size (100-200 %; the game's small fonts are about a millimetre tall on a phone),
  render resolution (1/2, 2/3, 5/6 or full), frame rate limit (30 or 60), *GPU clock* (Auto, Boost,
  Max: indirect ways to make the phone's GPU governor clock higher) with a line that shows the GPU's
  clock, range and load. Everything applies at once, also from the menu in the middle of a mission,
  and is stored with the game's other settings.
- **LAN play:** the project this port starts from had only a stub of the LAN lobby; the lobby of EA's
  source code is back (game list, Host Game with maps, rules and password, Join Game, nickname).
- Phone integration: the screen stays on while the game is in front (only then); the busy threads run
  on the fast CPU cores; leaving the game lets go of all touches; a crash writes a stack trace to the
  log.
- Fixes of the engine that also matter elsewhere, among them several 64-bit bugs: the network client
  crashed after a few minutes (a pointer array sorted in 4-byte steps), mission scripts passed pointers
  through 32-bit event parameters and fixed buffers too small for 10-digit object IDs (mission 4
  crashed), wide strings of the server settings were saved as their first letter; on a phone GPU every
  character was distorted (the skeleton was computed with 16-bit precision, because a GLSL ES sampler
  is low precision by default); without a saved key configuration no key worked in combat; menus kept
  fonts of the old size after a resolution change; effects showed as a white rectangle for a frame
  while their texture was loading; a tank far away cost hundreds of draw calls (the polygon sorter
  also took its opaque pass).

## Installing

1. **Game data.** From your copy of the game (Steam: `steamapps/common/Command & Conquer Renegade`)
   copy the `Data` folder and the other files of the game (about 1.4 GB; programs such as `*.exe` and
   `*.dll` are not needed, but do no harm) to the phone, into `~/.local/share/renegade.ggc-port/`.
   The names may keep their upper-case letters. With USB file transfer, put them into the phone's
   `Downloads` folder first, then move them in the Terminal app:

   ```sh
   mkdir -p ~/.local/share/renegade.ggc-port
   mv ~/Downloads/<your folder>/* ~/.local/share/renegade.ggc-port/
   ```

2. **The port.** Put the click package (from a release, or built as described below) into the phone's
   `Downloads` folder and install it in the Terminal app. Ubuntu Touch 24.04 has no `pkcon`; this asks
   the system's click installer directly:

   ```sh
   gdbus call --system --dest com.lomiri.click --object-path /com/lomiri/click \
     --method com.lomiri.click.Install "$HOME/Downloads/renegade.ggc-port_0.1.0_arm64.click"
   ```

   (with the file name of your package). A newer package installs over an older one with the same
   command; the game data and your settings stay. To remove it: the same command with
   `--method com.lomiri.click.Remove renegade.ggc-port`. The package uses the `unconfined` AppArmor
   template; running it confined was not tried.
3. Start "Renegade (port)" from the app drawer. The log of the last run is
   `~/.cache/renegade.ggc-port.log`; settings and saves are in `~/.local/share/Electronic Arts/Renegade`.
   On every start the launcher checks the data folder and, when it has changed, makes its tree of
   links with lower-case names again (`~/.cache/renegade.ggc-port/assets`): the game looks file names
   up in lower case.

## Building

On an Ubuntu 24.04 x86_64 machine (a PC or WSL2), in `ubuntu-touch/build`:

```sh
sudo ./setup-host.sh          # cross compiler, arm64 libraries, click (changes the apt sources, see the script)
./build-host-shaderc.sh       # bgfx's shader compiler for the build machine, from external/bgfx.cmake
./build.sh                    # the game; staged in ~/.cache/renegade-ut/stage
./make-click.sh               # the click package, in ~/.cache/renegade-ut
```

The scripts take their directories from environment variables (`GGC_WORK`, `GGC_BUILD_DIR`, ...), see
their headers. SDL3, SDL_mixer and bgfx are built from `external/` and linked statically; the program
needs only libraries that every Ubuntu Touch 24.04 phone has.

## Settings

Most settings are in the game: Options -> Touch & Display (see above). Environment variables (the click
launcher `click/run.sh` sets the defaults):

| Variable | Meaning |
|---|---|
| `GGC_RENDER_SCALE` | render resolution as a fraction of the screen until it is set in the menu (launcher: 0.6667) |
| `GGC_FONT_SCALE` | text size of the small fonts until it is set in the menu (launcher: 1.4) |
| `GGC_FRAME_RATE` | 30 or 60, until it is set in the menu (default 60) |
| `GGC_GPU_SYNC` | GPU clock mode until it is set in the menu: 0 Auto, 3 Boost (default), 1 Max |
| `GGC_SHADOWS_DEFAULT` | `0`: a new profile starts with the shadow maps off (launcher); they can be switched on in the game's performance settings |
| `GGC_PRESENT_THREAD` | `1`: present the window from a thread of its own (launcher); `0`: from the render thread |
| `GGC_MESH_LITE` | `0`: no per-vertex lit shaders (always the per-pixel ones) |
| `GGC_ROTATE` | `auto` (rotate only a portrait window), `90`, `270` |
| `GGC_TOUCH_CONTROLS` | `1`: touch controls |
| `GGC_TOUCH_LOOK_SPEED` | factor for the look speed of the swipe (default 1) |
| `GGC_SCREEN_KEYBOARD` | `0`: do not use the on-screen keyboard |
| `GGC_LAN_UNICAST` | `1`/`0`: also send lobby announcements directly to known players (default: only under WSL) |
| `GGC_BIG_CORES` | `0`: do not keep the busy threads on the fast CPU cores |
| `GGC_KEEP_SCREEN_ON` | `0`: let the screen turn off |
| `GGC_FULLSCREEN`, `GGC_WINDOW_SIZE` | full screen (launcher: 1) / window size such as `1600x900` (desktop) |
| `GGC_BGFX_PROFILE`, `GGC_DRAW_PROFILE` | `1`: every two seconds the render thread's timing, buffer updates, draw calls and the GPU clock go to the log |

## LAN play

- Works between copies of this port, and **both sides should run the same build**. The original
  Windows game was not tried.
- Tested: phone against a PC (the port running in WSL2, see [tools/pc-wsl](tools/pc-wsl/README.md)),
  in both directions: the PC hosts and the phone joins, and the other way round; several minutes of a
  match with moving and shooting on both sides, no lost connection, the phone at 60 frames per second.
  Two phones were not tested.
- The lobby uses UDP port 3373, the game UDP port 4848.
- While the phone hosts, keep the game in front: the phone shell suspends apps in the background, and
  the game stops for everyone.

## Known limitations

- No internet play: Westwood Online is closed, and the GameSpy code is switched off in the project
  this port starts from.
- The campaign was not played through to the end (see Status); the starts of missions 4 and 12 are the
  slowest places found.
- Shadow maps cost a quarter to a third of the frame rate on the tested phone; that is why they start
  switched off.
- The first time an opaque surface appears while its texture is still loading, it can show white for
  one frame.
- In mission 6 one scene with arriving troops does not play: its file (`X5C_Wintroops19.txt`) is
  missing from the game's data, the same with the original game.
- The parts of the dedicated server menus that save and load server settings and manage slave servers
  are switched off.

## Development tools

- The game's test feed: with `GGC_TOUCH_LIVE=<file>` the game reads lines appended to that file:
  touches, keys, screenshots and diagnostics (see `Code/Combat/touchcontrols.h` and
  `Code/Commando/ggcphone.cpp`). `tools/touchgen.py` writes gesture lines for it (and scripts for
  `GGC_TOUCH_SCRIPT`).
- `tools/make-icon.py`: makes the launcher icon from the game's own icon (`Code/Commando/Renegade.ico`,
  part of the source code that Electronic Arts released).
- `tools/pc-wsl`: playing against a phone from a Windows PC.

## Credits

- Electronic Arts: the original game and the release of its source code.
- Martin Büchler (lousyphreak): the project this port starts from, with SDL3, bgfx, SDL_mixer, its own
  Bink movie decoder, and Linux and browser builds.
- The Ubuntu Touch port: see the Git history. It was developed with the help of an AI coding
  assistant (Claude by Anthropic).
- Libraries: see [THIRD_PARTY.md](THIRD_PARTY.md).

## Contributing

A personal project: pull requests and issues are switched off. To take the port in another
direction, fork it (see [CONTRIBUTING.md](../CONTRIBUTING.md)).

## License

GNU General Public License v3 with the additional terms of Electronic Arts: see `LICENSE.md` in the
repository root. In short: no rights to EA's trademarks, no claim of affiliation with EA, and modified
versions must be marked as such. The game's data files are not covered by this license and are not
part of this repository.
