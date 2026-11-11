#!/usr/bin/env bash
# Run the locally built port against the original data in assets/original.
#
# On this machine the SDL3/libopenmpt/vorbis runtime lives in the user-space
# prefix, so tools/build-env.sh supplies LD_LIBRARY_PATH.  On a machine with
# system packages those prefix entries simply do not exist and the loader falls
# back to the system libraries.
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

exec ./build/arcade-lines --data assets/original "$@"
