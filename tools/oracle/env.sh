#!/usr/bin/env bash
# Shared environment for the live Arcade Lines 1.81 oracle.
#
# The oracle runs the original Windows build under Wine on a headless Xvfb
# display.  It is intentionally kept outside the repository: the original
# executable, assets, and Wine prefix are not redistributable.

export ORACLE_ROOT="${ORACLE_ROOT:-$HOME/opt/arcade}"
export ORACLE_PREFIX="${ORACLE_PREFIX:-$ORACLE_ROOT/root}"
export ORACLE_WINEPREFIX="${ORACLE_WINEPREFIX:-$ORACLE_ROOT/wineprefix}"
if [ -z "${ORACLE_GAME:-}" ]; then
  if [ -d "$HOME/workspace/game_install/Arcade Lines" ]; then
    export ORACLE_GAME="$HOME/workspace/game_install/Arcade Lines"
  elif [ -d "$ORACLE_ROOT/game" ]; then
    export ORACLE_GAME="$ORACLE_ROOT/game"
  else
    export ORACLE_GAME="$ORACLE_ROOT/installer/app"
  fi
fi
export ORACLE_DISPLAY="${ORACLE_DISPLAY:-:99}"
export ORACLE_SCREEN="${ORACLE_SCREEN:-1600x1200x24}"
export ORACLE_DESKTOP="${ORACLE_DESKTOP:-1600x1200}"

export PATH="$ORACLE_PREFIX/usr/bin:$PATH"
export LD_LIBRARY_PATH="$ORACLE_PREFIX/usr/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
export WINEPREFIX="$ORACLE_WINEPREFIX"
export WINEDEBUG="${WINEDEBUG:--all}"
export DISPLAY="$ORACLE_DISPLAY"

# Fontconfig and ImageMagick are extracted into the same user-space prefix.
export FONTCONFIG_FILE="${FONTCONFIG_FILE:-/tmp/fonts.conf}"
export MAGICK_CONFIGURE_PATH="$ORACLE_PREFIX/usr/lib/ImageMagick-7.1.2/config-Q16HDRI:$ORACLE_PREFIX/etc/ImageMagick-7"
export MAGICK_CODER_MODULE_PATH="$ORACLE_PREFIX/usr/lib/ImageMagick-7.1.2/modules-Q16HDRI/coders"
export MAGICK_FILTER_MODULE_PATH="$ORACLE_PREFIX/usr/lib/ImageMagick-7.1.2/modules-Q16HDRI/filters"
