#!/bin/bash
# Make the click package from the staged build (build.sh). The package holds the program, its compiled
# shaders, the four source files the dialogs read, the launcher script and the licenses - and no game
# data. Needs the "click" tool (setup-host.sh installs it).
# Environment: GGC_WORK, GGC_STAGE_DIR as in build.sh;
#              GGC_CLICK_OUT  where the .click file goes (default $GGC_WORK)
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
SRC=$(cd "$HERE/../.." && pwd)
WORK=${GGC_WORK:-$HOME/.cache/renegade-ut}
STAGE=${GGC_STAGE_DIR:-$WORK/stage}
OUT=${GGC_CLICK_OUT:-$WORK}
CLICK="$HERE/../click"
[ -x "$STAGE/Renegade" ] || { echo "nothing staged in $STAGE: run build.sh first"; exit 1; }

NAME=$(sed -n 's/^ *"name": *"\([^"]*\)".*/\1/p' "$CLICK/manifest.json")
ROOT="$WORK/click/$NAME"
rm -rf "$WORK/click"; mkdir -p "$ROOT/licenses"
cp "$CLICK/manifest.json" "$CLICK/renegade.apparmor" "$CLICK/renegade.desktop" "$CLICK/run.sh" \
   "$CLICK/icon.png" "$ROOT/"
cp "$STAGE/Renegade" "$ROOT/"
cp -r "$STAGE/generated" "$STAGE/code" "$ROOT/"
chmod +x "$ROOT/run.sh" "$ROOT/Renegade"

# licenses: the game's (GPL v3 with EA's additional terms) and those of every component built in
L="$ROOT/licenses"
E="$SRC/external"
cp "$SRC/LICENSE.md"                          "$L/Renegade-LICENSE.md"
cp "$HERE/../THIRD_PARTY.md"                  "$L/"
cp "$E/SDL/LICENSE.txt"                       "$L/SDL3-LICENSE.txt"
cp "$E/SDL_mixer/LICENSE.txt"                 "$L/SDL_mixer-LICENSE.txt"
cp "$E/SDL_mixer/src/timidity/COPYING"        "$L/TiMidity-COPYING.txt"
cp "$E/SDL_mixer/src/timidity/README"         "$L/TiMidity-README.txt"
cp "$E/bgfx.cmake/bgfx/LICENSE"               "$L/bgfx-LICENSE.txt"
cp "$E/bgfx.cmake/bx/LICENSE"                 "$L/bx-LICENSE.txt"
cp "$E/bgfx.cmake/bimg/LICENSE"               "$L/bimg-LICENSE.txt"
cp "$E/bgfx.cmake/LICENSE"                    "$L/bgfx.cmake-LICENSE.txt"
cp "$E/stb/LICENSE"                           "$L/stb-LICENSE.txt"
cp "$E/SDL_emfs/LICENSE"                      "$L/SDL_emfs-LICENSE.txt"

mkdir -p "$OUT"
(cd "$WORK/click" && click build --no-validate "$NAME" > /dev/null)
mv -f "$WORK/click/"*.click "$OUT/"
ls -la "$OUT"/*.click
