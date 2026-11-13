#!/usr/bin/env bash
# Start the headless original game.
#
# Prerequisites (see README.md):
#   * Wine + Xvfb available (system packages or the user-space prefix)
#   * ORACLE_GAME points at an extracted Arcade Lines 1.81 install
#   * bass.dll is next to "Arcade Lines.exe"
#
# A registered install starts directly in Regular mode.  If an evaluation
# build is used instead, its startup "unregistered evaluation" dialog is
# dismissed automatically.  Every fresh evaluation process is a fresh trial
# session; that build blocks starting further games after the first.
set -euo pipefail
cd "$(dirname "$0")"
. ./env.sh

if [ ! -f "$FONTCONFIG_FILE" ]; then
  mkdir -p /tmp/fc-cache
  cat > "$FONTCONFIG_FILE" <<EOF
<?xml version="1.0"?>
<!DOCTYPE fontconfig SYSTEM "fonts.dtd">
<fontconfig>
  <dir>$ORACLE_PREFIX/usr/share/fonts</dir>
  <cachedir>/tmp/fc-cache</cachedir>
</fontconfig>
EOF
fi

if ! xdotool search --name . >/dev/null 2>&1; then
  mkdir -p /tmp/xkb
  ln -sf "$ORACLE_PREFIX/usr/bin/xkbcomp" /tmp/xkb/xkbcomp
  nohup Xvfb "$ORACLE_DISPLAY" -screen 0 "$ORACLE_SCREEN" -nolisten tcp \
    -xkbdir "$ORACLE_PREFIX/usr/share/xkeyboard-config-2" -ac \
    >/tmp/oracle-xvfb.log 2>&1 &
  sleep 2
fi

wineserver -k >/dev/null 2>&1 || true
sleep 2

cd "$ORACLE_GAME"
nohup wine explorer "/desktop=Arcade,$ORACLE_DESKTOP" "Arcade Lines.exe" \
  >/tmp/oracle-game.log 2>&1 &
sleep 9

# "Evaluate Arcade Lines" in the startup registration dialog.  The registered
# install has no such dialog, so only click when it is actually present.
if xdotool search --name 'unregistered' >/dev/null 2>&1; then
  xdotool mousemove 951 718 click 1 || true
  sleep 2
fi

# The high-score window is created hidden by the app; leave it alone.
xdotool search --onlyvisible --name '.*' 2>/dev/null | while read -r w; do
  n=$(xdotool getwindowname "$w" 2>/dev/null || true)
  [ -n "$n" ] && echo "$w | $n"
done
