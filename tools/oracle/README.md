# Live oracle harness

This directory drives the **real Arcade Lines 1.81 Windows build** under Wine on
a headless Xvfb display.  It exists to answer fidelity questions that static
analysis cannot answer cleanly: exact HUD layout, menu contents, score
formatting, preview count, animation timing, and skin centring.

The original executable and assets are **not** part of this repository.  The
scripts expect a user-provided extracted install.

## Setup

The cleanest setup is to install the system packages (Arch names):

```bash
sudo pacman -S --needed base-devel git cmake ninja pkgconf \
  sdl3 sdl3_ttf libopenmpt libvorbis libogg \
  wine innoextract \
  xorg-server-xvfb xorg-xauth xorg-xkbcomp xkeyboard-config xdotool \
  imagemagick python-pillow python-numpy \
  alsa-utils pavucontrol ffmpeg \
  mesa vulkan-icd-loader \
  xorg-xprop xorg-xrandr \
  noto-fonts ttf-dejavu
```

If Wine needs 32-bit host libraries, enable `[multilib]` and add
`lib32-glibc lib32-gcc-libs`.

Alternatively, use the user-space prefix this recon used:

```text
~/opt/arcade/
  root/                 extracted Arch packages (wine, Xvfb, ImageMagick, ...)
  wineprefix/           WINEPREFIX
  installer/app/        extracted Arcade Lines 1.81 install
```

`env.sh` defaults to that layout.  Override `ORACLE_ROOT`, `ORACLE_PREFIX`,
`ORACLE_GAME`, or `ORACLE_DISPLAY` as needed.

The game needs `bass.dll` next to `Arcade Lines.exe`; the 1.81 installer
contains it.

## Run

```bash
tools/oracle/run.sh
```

This starts Xvfb `:99` at 1600x1200 if needed, launches the game in a Wine
virtual desktop, and dismisses the startup evaluation dialog.

## Capture

```bash
tools/oracle/capture.py --shot /tmp/oracle.png --out /tmp/oracle-content.png --json
tools/oracle/capture.py --port /tmp/port_game.png --json
```

`capture.py` finds the game canvas automatically, detects the 9x9 board, counts
preview balls, and emits JSON.  `--out` writes the cropped 1273x890 canvas.

## Compare

```bash
tools/oracle/compare.py --orig /tmp/oracle.png --port /tmp/port_game.png
```

The comparator searches for a small integer offset, then reports mean absolute
difference globally and for static/dynamic regions.

## Record animations

```bash
tools/oracle/record_score.py --out /tmp/score --seconds 2.0 --origin 163,177
tools/oracle/record_spawn.py --out /tmp/spawn --origin 163,177
tools/oracle/record_animation.py --out /tmp/anim --seconds 2.6 --png
```

Both use XWD (not ImageMagick `import`) because XWD captures 1600×1200 at well
over 60 fps.  Frames are parsed into memory immediately, so a 30 fps burst does
not fill `/tmp` (a small tmpfs on this machine).  `record_score.py` plans a
five-in-a-row, records every candidate move, and keeps the burst whose move
changes the score box.  For a port window moved to the top-left, use
`--origin 0,0`; the oracle at 1600×1200 uses `--origin 163,177`.

`record_animation.py` is the predictive variant: it records the move that will
complete a line.  Its planner can get stuck on lines that are "complete" only
through wildcards, so prefer `record_score.py` for normal clears.
`record_spawn.py` performs a non-scoring move and reports which cells gained a
new ball, which is how the 0.73 s / 0.10→1.00 plop timing was measured.

## Limits

* The evaluation build allows one game per process.  `Game > New Game` reaches
  a real `Game Over` dialog.  Restart the process for a fresh scenario.
* A patch at `Trial__IsValid` (`0x004aecc0`) was tried but did not unlock the
  build; the registration path is still unresolved.
* `Strategy Hints` and `Detailed Game Rules` open CHM files through `KeyHH.exe`
  and fail silently under Wine.  `About Arcade Lines` did not open in the
  evaluation build.  These are not useful visual oracles.
* Native Windows menu-bar pixels are not reproducible; match captions, order,
  grouping, and checked states, not font antialiasing.  The original also keeps
  the menu bar visible during play; the port currently shows its menu bar on
  the main-menu screen only.
* Audio is not initialised in the headless prefix; use the original OGG/XM
  assets and the port's own mixer.
* `/tmp` is a 2 GB tmpfs.  Do not write XWD bursts to it; the recorders keep
  frames in memory and only write the final PNG set.
* Xvfb cannot report a per-monitor content scale, so `SDL_GetWindowDisplayScale`
  stays 1.0 there.  Test display *sizes* with separate Xvfb servers
  (`-screen 0 1920x1080x24`, `-screen 0 2560x1440x24`) and use
  `ARCADELINES_DEBUG_DISPLAY=1` to log the metrics.  Real DPI changes need a
  desktop compositor or a second physical monitor.
