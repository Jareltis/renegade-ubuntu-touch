#!/bin/bash
# Build bgfx's shader compiler (shaderc) for the build machine. The game's shaders are compiled during
# the build, and a cross build cannot run a shaderc built for the phone. Built from the bgfx copy in
# external/bgfx.cmake of this repository (the same revision as the game's renderer), no download.
# Output: $GGC_WORK/host-tools/cmake/bgfx/shaderc   (GGC_WORK defaults to ~/.cache/renegade-ut)
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
SRC=$(cd "$HERE/../.." && pwd)
WORK=${GGC_WORK:-$HOME/.cache/renegade-ut}
BLD=$WORK/host-tools
mkdir -p "$WORK"
cmake -S "$SRC/external/bgfx.cmake" -B "$BLD" -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DBGFX_BUILD_TOOLS=ON -DBGFX_BUILD_TOOLS_SHADER=ON \
  -DBGFX_BUILD_TOOLS_GEOMETRY=OFF -DBGFX_BUILD_TOOLS_TEXTURE=OFF -DBGFX_BUILD_TOOLS_BIN2C=OFF \
  -DBGFX_BUILD_EXAMPLES=OFF -DBGFX_INSTALL=OFF
cmake --build "$BLD" --target shaderc -j "${GGC_JOBS:-$(nproc)}"
echo "host shaderc: $BLD/cmake/bgfx/shaderc"
