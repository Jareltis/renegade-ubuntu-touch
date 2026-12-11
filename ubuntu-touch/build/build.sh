#!/bin/bash
# Cross-build the game for Ubuntu Touch (arm64) and stage it: the stripped program, its compiled
# shaders and the four source files the game's dialogs read at run time. SDL3, SDL_mixer and bgfx are
# linked statically, so the program needs only libraries every Ubuntu Touch 24.04 phone has.
#
# Once before:  sudo ./setup-host.sh;  ./build-host-shaderc.sh
#
# Environment (all optional):
#   GGC_WORK          work directory              (default ~/.cache/renegade-ut)
#   GGC_BUILD_DIR     CMake build directory       (default $GGC_WORK/build-aarch64)
#   GGC_STAGE_DIR     output                      (default $GGC_WORK/stage)
#   GGC_HOST_SHADERC  shaderc from build-host-shaderc.sh  (default $GGC_WORK/host-tools/cmake/bgfx/shaderc)
#   GGC_JOBS          parallel jobs               (default: number of CPUs)
# The unstripped program stays in $GGC_BUILD_DIR/bin/Renegade: with it, the stack trace that a crash
# writes into the log can be turned into source lines (aarch64-linux-gnu-addr2line -f -C -e ...).
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
SRC=$(cd "$HERE/../.." && pwd)
WORK=${GGC_WORK:-$HOME/.cache/renegade-ut}
BLD=${GGC_BUILD_DIR:-$WORK/build-aarch64}
STAGE=${GGC_STAGE_DIR:-$WORK/stage}
SHADERC=${GGC_HOST_SHADERC:-$WORK/host-tools/cmake/bgfx/shaderc}

[ -x "$SHADERC" ] || { echo "host shaderc not found at $SHADERC: run build-host-shaderc.sh first"; exit 1; }

if [ ! -f "$BLD/build.ninja" ]; then
  cmake -S "$SRC" -B "$BLD" -G Ninja \
    -DCMAKE_TOOLCHAIN_FILE="$HERE/aarch64-toolchain.cmake" \
    -DCMAKE_BUILD_TYPE=RelWithDebInfo \
    -DCMAKE_C_FLAGS="-fsigned-char" -DCMAKE_CXX_FLAGS="-fsigned-char" \
    -DRENEGADE_HOST_SHADERC="$SHADERC" \
    -DRENEGADE_STAGE_ASSETS=OFF -DRENEGADE_BGFX_GLES=ON \
    -DSDL_X11=OFF -DSDL_WAYLAND=ON -DSDL_WAYLAND_LIBDECOR=OFF -DSDL_KMSDRM=OFF -DSDL_VULKAN=OFF \
    -DSDL_OPENGL=OFF -DSDL_OPENGLES=ON \
    -DSDL_PULSEAUDIO=ON -DSDL_PIPEWIRE=OFF -DSDL_ALSA=ON -DSDL_JACK=OFF -DSDL_SNDIO=OFF \
    -DBGFX_WITH_WAYLAND=ON
fi
cmake --build "$BLD" --target Commando -j "${GGC_JOBS:-$(nproc)}"

# --- stage ---------------------------------------------------------------------------------------
rm -rf "$STAGE"
mkdir -p "$STAGE/generated/bgfx-shaders"
aarch64-linux-gnu-strip --strip-unneeded -o "$STAGE/Renegade" "$BLD/bin/Renegade"
cp -r "$BLD/Code/ww3d2/generated/bgfx-shaders/essl" "$STAGE/generated/bgfx-shaders/"
find "$STAGE/generated" -name "*.d" -delete
# the dialogs read these source files at run time; the game looks names up in lower case
for f in Code/Commando/chat.rc Code/Commando/resource.h Code/Commando/dialogresource.h Code/Combat/string_ids.h; do
  low=$(printf '%s' "$f" | tr 'A-Z' 'a-z')
  mkdir -p "$STAGE/$(dirname "$low")"
  cp "$SRC/$f" "$STAGE/$low"
done
du -sh "$STAGE"
echo "staged in $STAGE"
