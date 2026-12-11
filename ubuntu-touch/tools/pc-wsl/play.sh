#!/bin/bash
# Play the port on a Windows PC inside WSL2 (shown through WSLg), for example over the LAN against a
# phone running the same build. Mouse and keyboard as on any desktop.
#
#   GGC_BUILD      the desktop build of the game: its CMake build directory (with bin/Renegade and the
#                  compiled shaders in Code/ww3d2/generated), see README.md in this folder
#   GGC_DATA       folder of your copy of the game, for example
#                  /mnt/c/Program Files (x86)/Steam/steamapps/common/Command & Conquer Renegade
#   GGC_PC_HOME    where the game keeps its settings and saves (default ~/.local/share/renegade-pc)
#
# The game looks file names up in lower case: this script keeps a tree of links with lower-case names
# to the game data, the build's shaders and the source files the dialogs read ($GGC_PC_HOME/assets).
# For LAN games WSL has to see the home network: see README.md in this folder (mirrored networking and
# a firewall rule). Both sides of a LAN game must run the same build of the port.
# usage: play.sh [game arguments]
set -u
HERE=$(cd "$(dirname "$0")" && pwd)
SRC=$(cd "$HERE/../../.." && pwd)
BUILD=${GGC_BUILD:?set GGC_BUILD to the desktop build directory of the game}
DATA=${GGC_DATA:?set GGC_DATA to the folder of your copy of the game}
GAME=$BUILD/bin/Renegade
SHADERS=$BUILD/Code/ww3d2/generated
[ -x "$GAME" ] || { echo "no program at $GAME"; exit 1; }
[ -d "$SHADERS/bgfx-shaders" ] || { echo "no compiled shaders in $SHADERS"; exit 1; }
[ -n "$(find -L "$DATA/" -maxdepth 2 -iname always.dat -print 2>/dev/null | head -n 1)" ] || { echo "no game data in $DATA"; exit 1; }
if pgrep -x Renegade > /dev/null; then echo "the game is already running"; exit 1; fi

PC_HOME=${GGC_PC_HOME:-$HOME/.local/share/renegade-pc}
A=$PC_HOME/assets
mkdir -p "$PC_HOME"
LIST=$(cd "$DATA" && find -L . -type f | LC_ALL=C sort)
STAMP=$(printf '%s\n%s\n' "$DATA" "$LIST" | md5sum | cut -d' ' -f1)
if [ ! -d "$A" ] || [ "$(cat "$PC_HOME/assets.stamp" 2>/dev/null)" != "$STAMP" ]; then
  echo "linking the game data..."
  rm -rf "$A"
  mkdir -p "$A"
  printf '%s\n' "$LIST" | while IFS= read -r f; do
    rel=${f#./}
    low=$(printf '%s' "$rel" | tr 'A-Z' 'a-z')
    case "$low" in
      data/save/*) continue ;;
      data/*|html/*|internet/*) ;;
      */*) continue ;;
      *.exe|*.dll|*.asi|*.m3d|*.bmp|*.ico|*.doc|*.xml|*.vdf|*.pdf) continue ;;
    esac
    mkdir -p "$A/$(dirname "$low")"
    ln -sf "$DATA/$rel" "$A/$low"
  done
  echo "$STAMP" > "$PC_HOME/assets.stamp"
fi
ln -sfn "$SHADERS" "$A/generated"
for f in Code/Commando/chat.rc Code/Commando/resource.h Code/Commando/dialogresource.h Code/Combat/string_ids.h; do
  low=$(printf '%s' "$f" | tr 'A-Z' 'a-z')
  mkdir -p "$A/$(dirname "$low")"
  ln -sf "$SRC/$f" "$A/$low"
done

export HOME=$PC_HOME XDG_DATA_HOME=$PC_HOME/.local/share
mkdir -p "$XDG_DATA_HOME"
export XDG_RUNTIME_DIR=/mnt/wslg/runtime-dir WAYLAND_DISPLAY=wayland-0 SDL_VIDEO_DRIVER=wayland
export PULSE_SERVER=unix:/mnt/wslg/PulseServer
# the GPU of the PC through WSL's D3D12 driver
export LD_LIBRARY_PATH=/usr/lib/wsl/lib GALLIUM_DRIVER=d3d12 LIBGL_ALWAYS_SOFTWARE=0
export GGC_WINDOW_SIZE=${GGC_WINDOW_SIZE:-1600x900}
unset GGC_TOUCH_CONTROLS GGC_ROTATE GGC_RENDER_SCALE GGC_TOUCH_LIVE GGC_FULLSCREEN
cd "$A" || exit 1
echo "LAN address of this PC: $(ip route get 1.1.1.1 2>/dev/null | sed -n 's/.* src \([0-9.]*\).*/\1/p')"
exec "$GAME" --game-data-dir "$A" --renderer opengles "$@" > "$PC_HOME/renegade.log" 2>&1
