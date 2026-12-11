#!/bin/sh
# Launcher of the click package. The game data (the Data folder and the other files of your own copy
# of the game) is looked up in $GGC_RENEGADE_DATA, then in ~/.local/share/renegade.ggc-port.
# The game's file layer looks names up in lower case, so the launcher keeps a tree of links with
# lower-case names to that data in ~/.cache/renegade.ggc-port/assets (made again whenever the data
# changes), together with the package's compiled shaders and the source files the game's dialogs read.
# The log of the last run is ~/.cache/renegade.ggc-port.log (the one before: .log.1). The game keeps
# its settings and saves in ~/.local/share/Electronic Arts/Renegade.
APPDIR=$(cd "$(dirname "$0")" && pwd)
CACHE=$HOME/.cache/renegade.ggc-port
LOG=$HOME/.cache/renegade.ggc-port.log
mkdir -p "$CACHE"
[ -f "$LOG" ] && mv -f "$LOG" "$LOG.1"

DATA=""
for d in "${GGC_RENEGADE_DATA:-}" "$HOME/.local/share/renegade.ggc-port"; do
  [ -n "$d" ] && [ -d "$d" ] || continue
  if [ -n "$(find -L "$d/" -maxdepth 2 -iname always.dat -print 2>/dev/null | head -n 1)" ]; then
    DATA=$(cd "$d" && pwd)
    break
  fi
done
if [ -z "$DATA" ]; then
  echo "Game data not found. Copy the files of your copy of the game (the Data folder and the rest) to $HOME/.local/share/renegade.ggc-port" > "$LOG"
  exit 1
fi

# The asset folder: the same selection as the game's own build scripts (cmake/stage_game_assets.py):
# Data, HTML and Internet without data/save, and the loose files of the installation except programs
# and documents.
A=$CACHE/assets
LIST=$(cd "$DATA" && find -L . -type f | LC_ALL=C sort)
STAMP=$(printf '%s\n%s\n' "$DATA" "$LIST" | md5sum | cut -d' ' -f1)
if [ ! -d "$A" ] || [ "$(cat "$CACHE/assets.stamp" 2>/dev/null)" != "$STAMP" ]; then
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
  echo "$STAMP" > "$CACHE/assets.stamp"
fi
ln -sfn "$APPDIR/generated" "$A/generated"
ln -sfn "$APPDIR/code" "$A/code"

export SDL_VIDEO_DRIVER=wayland
export GGC_ROTATE=${GGC_ROTATE:-auto}
export GGC_FULLSCREEN=1
export GGC_TOUCH_CONTROLS=${GGC_TOUCH_CONTROLS:-1}
# Defaults until the player changes them in Options -> Touch & Display (render resolution 2/3 of the
# screen, text size 140 %: the game's small fonts are about a millimetre tall on a phone)
export GGC_RENDER_SCALE=${GGC_RENDER_SCALE:-0.6667}
export GGC_FONT_SCALE=${GGC_FONT_SCALE:-1.4}
# a new profile starts with the renderer's shadow maps off (they cost a quarter to a third of the frame
# rate on a Mali-G76); they can be switched on in the game's settings
export GGC_SHADOWS_DEFAULT=${GGC_SHADOWS_DEFAULT:-0}
# the window is presented by a thread of its own: libhybris' eglSwapBuffers waits for the GPU, and on
# the render thread it kept the CPU and the GPU from working at the same time
export GGC_PRESENT_THREAD=${GGC_PRESENT_THREAD:-1}
# GPU clock until the player picks one in Options -> Touch & Display: 3 = Boost
export GGC_GPU_SYNC=${GGC_GPU_SYNC:-3}
cd "$A" || exit 1
exec "$APPDIR/Renegade" --game-data-dir "$A" --renderer opengles "$@" >> "$LOG" 2>&1
