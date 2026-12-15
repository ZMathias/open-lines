#!/usr/bin/env bash
# Build environment for the port on this machine.
#
# The host has no system compiler, so a GCC/CMake/Ninja toolchain is extracted
# into the user-space prefix by /home/archvm/opt/arcade/resolve_build.py.
#
# With the system packages installed (base-devel, cmake, ninja, sdl3,
# sdl3_ttf, libopenmpt, libvorbis, libogg), this script is unnecessary; use
# cmake directly.
#
# Usage:
#   . tools/build-env.sh
#   cmake --build build -j

export ARC="${ARC:-/home/archvm/opt/arcade/root}"

if [ -d "$ARC" ]; then
  export PATH="$ARC/usr/bin:$PATH"
  export LD_LIBRARY_PATH="$ARC/usr/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
  export PKG_CONFIG_PATH="$ARC/usr/lib/pkgconfig:$ARC/usr/share/pkgconfig${PKG_CONFIG_PATH:+:$PKG_CONFIG_PATH}"
  export PKG_CONFIG_SYSROOT_DIR="$ARC"
fi

# Configure once:
#   cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
# Then:
#   cmake --build build -j
