#!/bin/bash
# Prepare an Ubuntu 24.04 x86_64 machine (a PC or a WSL2 distribution) for cross-building the port:
# the host toolchain, the arm64 cross compiler, the arm64 development libraries (multiarch) and the
# "click" packaging tool. Run as root (sudo). Changes the apt sources: amd64 stays on the usual mirror,
# arm64 packages come from ports.ubuntu.com.
set -euo pipefail
export DEBIAN_FRONTEND=noninteractive
SRC=/etc/apt/sources.list.d/ubuntu.sources
if [ -f $SRC ] && ! grep -q "^Architectures: amd64" $SRC; then
  sed -i 's/^Types: deb$/Types: deb\nArchitectures: amd64/' $SRC
fi
cat > /etc/apt/sources.list.d/ports-arm64.sources <<'EOS'
Types: deb
URIs: http://ports.ubuntu.com/ubuntu-ports/
Suites: noble noble-updates noble-security
Components: main restricted universe multiverse
Architectures: arm64
Signed-By: /usr/share/keyrings/ubuntu-archive-keyring.gpg
EOS
dpkg --add-architecture arm64
apt-get update -q
apt-get install -y -q --no-install-recommends \
  build-essential cmake ninja-build git pkg-config python3 ca-certificates file click \
  gcc-aarch64-linux-gnu g++-aarch64-linux-gnu binutils-aarch64-linux-gnu \
  libwayland-bin wayland-protocols \
  libwayland-dev:arm64 libxkbcommon-dev:arm64 \
  libpulse-dev:arm64 libasound2-dev:arm64 \
  libegl-dev:arm64 libgles-dev:arm64 libudev-dev:arm64 libdbus-1-dev:arm64
aarch64-linux-gnu-g++ --version | head -1
cmake --version | head -1
echo "build machine ready"
