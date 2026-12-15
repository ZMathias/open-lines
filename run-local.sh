#!/usr/bin/env bash
# Run the locally built port against an original Arcade Lines data directory.
#
# Priority:
#   1. ARCADELINES_DATA, if set
#   2. assets/original (the git-ignored development copy)
#   3. ../game_install/Arcade Lines (the registered install in this workspace)
#   4. game_install/Arcade Lines
#
# The original data is never committed.  On this machine the SDL3/libopenmpt/
# vorbis runtime lives in the user-space prefix, so tools/build-env.sh supplies
# LD_LIBRARY_PATH.  On a machine with system packages those prefix entries
# simply do not exist and the loader falls back to the system libraries.
set -euo pipefail
cd "$(dirname "$0")"

if [ -f tools/build-env.sh ]; then
  . tools/build-env.sh
fi

if [ ! -x build/arcade-lines ]; then
  echo "build/arcade-lines is missing. Build it with:" >&2
  echo "  . tools/build-env.sh" >&2
  echo "  cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release" >&2
  echo "  cmake --build build -j" >&2
  exit 1
fi

DATA_DIR="${ARCADELINES_DATA:-assets/original}"
if [ ! -d "$DATA_DIR" ]; then
  for candidate in "../game_install/Arcade Lines" "game_install/Arcade Lines" "$HOME/opt/arcade/game"; do
    if [ -d "$candidate" ]; then
      DATA_DIR="$candidate"
      break
    fi
  done
fi
if [ ! -d "$DATA_DIR" ]; then
  echo "No Arcade Lines data found." >&2
  echo "Set ARCADELINES_DATA to your install, or copy its data to assets/original." >&2
  exit 1
fi

exec ./build/arcade-lines --data "$DATA_DIR" "$@"
