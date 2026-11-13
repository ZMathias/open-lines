# 09 — Session handoff (live oracle recon)

This is the recovery document for the recon session that ran the original
Arcade Lines 1.81 headless and compared it with the port.  Read this first if
the chat context was cleared.  It contains the setup, exact paths, verified
ground truth, harness usage, the RE mapping, and the remaining work.

Companion chapters:
[08 — Live oracle](08-live-oracle.md) and
[10 — Open issues for the next investigation session](10-open-issues.md).

---

## 1. Current state in one paragraph

The original Windows build runs headless under Wine on Xvfb.  The port's
set-3 static art is already pixel-accurate.  P0 HUD, P1 menu, P3 set1/set2 HUD
scaling, P4 window behaviour, and the P2 animation loop have now been
implemented and verified.  The spawn/queue model was corrected against the
binary: fresh Regular shows 2 preview balls, clean moves inject exactly the
queued balls, and clears do not refill.  A harness exists under
`tools/oracle/`, and a local GCC/CMake/Ninja toolchain builds the port via
`tools/build-env.sh`.  The evaluation build only allows one game per process,
so multi-mode tests require a process restart or a registration unlock.

---

## 1a. What changed in the implementation pass

Build:

* `gcc 16.2.1`, `binutils`, `ninja`, `cmake`, `pkgconf` and `openssl` were
  extracted into `/home/archvm/opt/arcade/root` with
  `resolve_build.py`; no system compiler is required.
* `tools/build-env.sh` sets `PATH`, `LD_LIBRARY_PATH`, `PKG_CONFIG_PATH` and
  `PKG_CONFIG_SYSROOT_DIR`.  Configure once with
  `cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release`, then
  `cmake --build build -j`.

HUD (`src/main.cpp`):

* Score is `%d`, not `%06d`.
* Score/time digits are blue with a white outline, drawn at 0.92× the font
  atlas cell, centred on both axes (`scorey`/`timey` are centres).
* Preview count is the factory queue length, not `nextNewBalls + 1`.
  Fresh Regular shows **2**, not 3.
* Preview origin is `previewY - cell/2` (first ball centred on `previewy`).
* Sound/music sprites are invisible clickable hotspots; toggling applies and
  saves settings.
* HUD caption/button sprites are blitted 1:1.  The old extra
  `backgroundW/1273` scale made all set1/set2 HUD art too small.
* Menu tree now matches 1.81: `Game Mode`, `Style > Blue Star`, `Music`,
  `Special FX`, `More Games`, exact Game/Help order.
* `applyWindowSize()` maximises to the usable display and centres the logical
  frame at integer scale, matching the original.

Game (`src/game.cpp` / `src/game.h`):

* Normal clears now create a `Dissolve` (shrinking ball + additive
  `glitzern2` sparkle) instead of the fireball.
* Fireball `explosion0..13` frames are reserved for dynamite clears.
* A `ScorePopup` shows the move score over the destination cell for ~0.8 s.
* Move speed is ≈0.10 s per cell (was 0.065 s), measured from the oracle.
* Spawn/plop is 0.73 s with scale 0.10→1.00 (was 0.22 s, 0.55→1.00),
  measured from a non-clearing move.
* Fan-blown balls slide to the far end of their line instead of teleporting.
* Spawn/queue model now matches the binary:
  - the preview vector *is* the queue; its length is the next injection count;
  - every completed move advances the schedule, clears included;
  - clean moves drain the queue and refill it with the throttled
    `nextNewBalls`; clear moves inject/refill nothing unless the board is empty;
  - placement is uniform over the current empty cells, with no rejection rules;
  - near-full throttle: `empty <= 8` subtracts 2 (or 1 if count <= 2),
    `empty <= 32` subtracts 1, cap 9.
* Difficult's built-in fallback start rate is 4, not 5 (the `.fpl` already had
  4; 5 was saved mid-game state).
* Dissolve lifetime 0.65 s; sparkle follows the `.als`
  `set3_sfx0part1/part2` parameters (0.231→1.0→0.231 scale, 0→83→166°).
* The engine's animation step is ≈45.6 ms; the 5-frame propeller cycle and the
  14-frame fireball use it (fireball ≈0.64 s, was 0.45 s).

Assets (`src/assets.cpp` / `src/assets.h`):

* Loads the per-set `bluestar_set{1,2,3}_glitzern2.tga` sparkle with additive
  blending.

Harness:

* `tools/oracle/record_animation.py` — XWD-based in-memory recorder
  (no tmpfs exhaustion; 30 fps cap).
* `tools/oracle/record_score.py` — plans a five-in-a-row, records every
  candidate move, keeps the burst whose move changes the score.  Supports
  `--origin 163,177` for the oracle and `--origin 0,0` for a port window moved
  to the top-left.
* `tools/oracle/record_spawn.py` — performs a non-scoring move and records the
  spawn/plop burst, reporting which cells gained a new ball.

Verified results:

* Set3 title 0.065, buttons 0.045, preview caption 0.070 mean abs diff.
* Set2 button region 0.06, score caption 0.06, title 0.28, preview caption 0.22.
* Score `0` bbox: original 147..178 × 289..331; port 146..177 × 289..330.
* Regular fresh preview: 2 balls at the correct centres (164/254 content bands);
  a clean move spawns those 2 and refills the queue to 2.

---

## 1b. Next session priorities

The four user-reported defects from the previous session were fixed at
`616fdff`:

1. soundtrack loading/mute handling;
2. ball SFX contract (one spawn plop per batch, one removal sound per
   dissolved structure, silent selection/move);
3. integer frame origin and green-ball crop alignment;
4. Win95 chrome replaced by a rendered launcher and an always-visible 44 px
   ribbon above the canvas.

The current priorities are:

1. verify the soundtrack and SFX audibly on a real PipeWire/PulseAudio device;
2. capture the fan-slide curve and dynamite duration directly from the
   registered 1.81 oracle;
3. test real HiDPI/multi-monitor behaviour with a compositor;
4. work through [07 — Open questions](07-open-questions.md) and the
   engineering/release backlog.

The registered install at `/home/archvm/workspace/game_install/Arcade Lines`
removes the old one-game-per-process oracle blocker.

---

## 2. Machine and tooling

Host: Arch Linux, user `archvm`.  `git` is now installed system-wide.  A
user-space GCC/CMake/Ninja toolchain is extracted under
`/home/archvm/opt/arcade/root`; use `tools/build-env.sh`.

For a clean system-wide setup, install:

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

Enable `[multilib]` and add `lib32-glibc lib32-gcc-libs` only if Wine needs
32-bit host libraries.

A user-space prefix was built without root:

```text
/home/archvm/opt/arcade/
  root/                 extracted Arch packages
  wineprefix/           WINEPREFIX
  installer/app/        extracted Arcade Lines 1.81 install
  pkgs/ pkgs2/ ...      downloaded .pkg.tar.zst files
  resolve.py            dependency resolver/downloader
```

`root/` contains Wine 11.21, Xvfb, ImageMagick 7, xdotool, UPX 5.2,
innoextract, SDL3, SDL3_ttf, libopenmpt, libvorbis, Pillow and NumPy.

Always source the environment:

```bash
. /home/archvm/workspace/arcade-lines-port/tools/oracle/env.sh
```

or set:

```bash
export ARC=/home/archvm/opt/arcade/root
export PATH=$ARC/usr/bin:$PATH
export LD_LIBRARY_PATH=$ARC/usr/lib
export DISPLAY=:99
export WINEPREFIX=/home/archvm/opt/arcade/wineprefix
```

### Xvfb quirk

Xvfb hardcodes `/usr/bin/xkbcomp`.  The extracted binary was patched at file
offset `0x18adb7` from `/usr/bin` to `/tmp/xkb` (same length), and
`/tmp/xkb/xkbcomp` is a symlink to the extracted xkbcomp.  Start Xvfb with:

```bash
Xvfb :99 -screen 0 1600x1200x24 -nolisten tcp \
  -xkbdir $ARC/usr/share/xkeyboard-config-2 -ac
```

`/tmp/xkb`, `/tmp/fonts.conf`, and the Xvfb patch are outside the repo and may
need recreating after a reboot.

### ImageMagick

If `import`/`magick` complains about coders or delegates:

```bash
export MAGICK_CONFIGURE_PATH=$ARC/usr/lib/ImageMagick-7.1.2/config-Q16HDRI:$ARC/etc/ImageMagick-7
export MAGICK_CODER_MODULE_PATH=$ARC/usr/lib/ImageMagick-7.1.2/modules-Q16HDRI/coders
export MAGICK_FILTER_MODULE_PATH=$ARC/usr/lib/ImageMagick-7.1.2/modules-Q16HDRI/filters
```

### Build tools

A user-space GCC/CMake/Ninja toolchain is now extracted into
`/home/archvm/opt/arcade/root` by `resolve_build.py` (gcc 16.2.1, binutils,
ninja, cmake, pkgconf, openssl).  Source `tools/build-env.sh` before building:

```bash
. tools/build-env.sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```

`PKG_CONFIG_SYSROOT_DIR=$ARC` is required so the extracted `.pc` files resolve
headers and libraries under the prefix.  Do not use the system `/usr/bin/c++`
(the host has no compiler).  `git` is still missing; the repo can be edited
without it, but installing `git` remains useful for history.

---

## 3. Original game installation

Installer:

```text
/home/archvm/workspace/ArcadeLines-1.81/arclines.exe
```

It is an Inno Setup 5.3.6 installer.  Extracted with:

```bash
innoextract -e -d /home/archvm/opt/arcade/installer \
  /home/archvm/workspace/ArcadeLines-1.81/arclines.exe
```

Result: `/home/archvm/opt/arcade/installer/app/`.

Important files:

| File | Notes |
| --- | --- |
| `Arcade Lines.exe` | original 1.81, 3,705,344 bytes, sha256 `c0cb18a5c194ee97b9d1c9a2ad7d9b6dce3799aa9e6123c3bc08bfc92c8bacfe` |
| `Arcade Lines.orig2.exe` | backup of the original |
| `Cracked.exe` | unpacked `Crack/Arcade Lines.exe`, 3,705,344 bytes, sha256 `d7c22861031d567a4acd3b0d67a3bfb69f3b5dfac188d0b2814de27f7d10a56d` |
| `Arcade Lines.patched.exe` | original with the `Trial__IsValid` patch; did **not** unlock |
| `bass.dll` | required by the game; 97,336 bytes |
| `resources/ sound/ fpl/ hints/` | full original data |
| `languages.rc`, CHMs, `KeyHH.exe` | help/localisation |

The crack is **not effective** in this setup: it still reports
`UNREGISTERED EVALUATION COPY`.  Do not waste time assuming it unlocks.

Launch (virtual desktop is important for focus and input):

```bash
cd /home/archvm/opt/arcade/installer/app
wine explorer /desktop=Arcade,1600x1200 "Arcade Lines.exe"
```

Wait ~9s, then dismiss the startup registration dialog by clicking
**Evaluate Arcade Lines** at screen `(951, 718)`.

The app also creates a hidden `Top Ten Highscores` window; ignore it unless it
is visible.

---

## 4. Verified ground truth

### 4.1 Canvas and centring

The original maximises its window and centres the selected skin inside the
client area.  It does **not** resize the window to the skin.

| Skin | Native size | Screen position at 1600×1200 |
| --- | --- | --- |
| Small (set1) | 578×404 | (511, 421) |
| Medium (set2) | 913×638 | (344, 303) |
| Big (set3) | 1273×890 | (163, 177) |

All content is centred.

### 4.1a DPI and multi-monitor

The original is non-DPI-aware.  Moving it from a 1080p 100% monitor to a 1440p
monitor with higher OS scaling lets Windows/Wine bitmap-scale the window; it
can become blurry, oversized, clipped, or repositioned.  That is an OS/Wine
artifact, not game logic.

The port now uses the window's current display (`SDL_GetDisplayForWindow`), not
the primary display, and handles:

* `SDL_EVENT_WINDOW_DISPLAY_CHANGED`
* `SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED`
* `SDL_EVENT_DISPLAY_CONTENT_SCALE_CHANGED`
* `SDL_EVENT_DISPLAY_USABLE_BOUNDS_CHANGED`
* `SDL_EVENT_WINDOW_SHOWN`

`refreshDisplayMetrics()` re-queries `SDL_GetWindowDisplayScale()` and converts
the logical usable bounds to physical pixels before choosing set1/set2/set3.
`applyWindowSize()` maximises to the window's current display.  The integer
scale policy is retained: a 150% 1440p display shows the skin crisp at 1×
physical pixels rather than fractional-scaled, so it is smaller than the
OS-scaled original but never clipped or broken.

Verified frame placement: 1600×1200 → (163,155); 1920×1080 → (323,95);
2560×1440 → (643,275).  Set `ARCADELINES_DEBUG_DISPLAY=1` to log the display ID,
scale, usable bounds, and computed asset bounds.

### 4.2 Set-3 pixel comparison

| Region | Mean abs diff | Pixels > 10 |
| --- | ---: | ---: |
| Title | 0.065 | 0.0% |
| Sound/music buttons | 0.045 | 0.0% |
| Preview caption | 0.070 | 0.0% |
| Board grid | identical columns/rows | — |

Global set-3 diff is now 4.13 (was 5.62 before the HUD fixes), almost entirely
dynamic balls/preview/score.  **Do not rewrite the set-3 renderer.**

Set1/set2 were previously blamed on resampling.  The real bug was double
scaling of HUD sprites (`.als` rectangles are already per-set native sizes).
After the fix, set2's button region is pixel-identical (0.06) and its score
caption/title/preview caption are 0.06/0.28/0.22.  The remaining set1/set2
background difference is the resampling kernel (~0.4 levels).

### 4.3 Score formatting

The original does **not** zero-pad.  A verified six-ball clear produced:

```text
Score: 5
```

not `000005`.  The digits are blue with a white outline, drawn at ~0.92× the
font-atlas cell, and centred on `scorey` (which is the vertical centre, not the
top edge).  The port now uses `%d`, `drawBitmapTextOutlined()`, and centres on
both axes.

### 4.4 Preview column

The preview is the ball-factory queue.  Its length is the number of balls that
will be injected on the next clean move; there is no `+1` lookahead.
`DrawPreview` stops at the skin's `max_preview_size` (8).

A frozen fresh-game capture shows **2** balls in Regular.  The earlier note of
3 was wrong: it came from a mid-game capture with an accumulated queue, or from
counting the "Next Balls" caption band as a ball.  Fresh counts:

| Mode | Initial preview |
| --- | ---: |
| Kids, Easy, Regular | 2 |
| Difficult, Pro | 4 |
| Regular Lite, Custom, Time Based | 3 |

The queue can grow when the board is crowded: `InjectBalls` stops at zero empty
cells and leaves leftovers queued, then the refill appends more.

**Vertical origin.**  `.als` `set3_previewy = 195` is the **centre** of the
first ball, not the top-left.  Original centres: 195, 286, 377, …  The port
draws at `previewY - cell/2 + i * (cell + gap)`.

Relevant code: `src/main.cpp` `drawHud()`, `src/game.cpp` spawn/queue helpers.

### 4.5 Menu bar

Real order:

```text
Game | Game Mode | Graphics Settings | Sound Volume | More Games | Help
```

**Game**

```text
New Game
Highscores
Reset Highscores
---
See Statistics
---
✓ Resume last Game on Startup
  Show Hints During Game
---
Quit
```

**Game Mode**

```text
Kids
Easy
✓ Regular
Regular Lite Edition
Difficult
Pro
---
Custom
Time Based
---
Adjust Custom Game Mode
```

**Graphics Settings**

```text
Graphics Size > Small / Medium / ✓ Big
Style         > ✓ Blue Star
```

**Sound Volume**

```text
Music      > Off / 10% / 20% / 30% / ✓ 40% / 50% / 60% / 70% / 80% / 90% / Full
Special FX > Off / 10% / 20% / 30% / 40% / 50% / 60% / ✓ 70% / 80% / 90% / Full
```

**More Games**

```text
3D Morris
Gemsweeper
```

**Help**

```text
How To Play
Strategy Hints
Detailed Game Rules
---
Order Full Version
---
Recommend Arcade Lines
FREE Lobstersoft Newsletter
Send us a Testimonial
---
Check for latest version
Report a Technical Problem
---
Enter Registration Code
Lost your registration code?
---
About Arcade Lines
```

Promotional/registration items are intentionally omitted by the port.  Match
the captions/order of the non-promotional items.

Port data lives in `src/main.cpp` around lines 80–125.  Current wrong labels:
`Game Difficulty`, `Skins`, `Standard`, `Music Volume`, `Sound Effects`, and
the extra `Port Settings...` entry.

### 4.6 Verified screens and window titles

| Screen | X title | Size |
| --- | --- | --- |
| Highscores | `Arcade Lines Highscores` | 632×442 |
| Statistics | `Arcade Lines Game Statistics` | 636×451 |
| Game Over | `Game Over` | 339×235 |
| How To Play | `How to Play Arcade Lines` | 510×436 |
| Startup nag | `Welcome! This is an unregistered evaluation version of Arcade Lines.` | 545×377 |

`Game Over` contains “Highest-Scoring Move … Points”, `OK`, `More Statistics`.

`How To Play` is the built-in five-page tutorial and works.  `Strategy Hints`
and `Detailed Game Rules` are CHM files opened through `KeyHH.exe`; they fail
silently under Wine.  `About Arcade Lines` did not open in the evaluation
build.

---

## 5. Trial / registration blocker

The evaluation build allows **one game per process**.  `Game > New Game`
immediately opens a real `Game Over` dialog.  Restart the process for another
scenario.

RE facts:

- `Trial has expired!` string at `0x006afa9b`; xref at `0x00505985`.
- Containing function: `0x00505730` → renamed
  `TFivepGame__CheckTrialAndStart`.
- It calls `0x00430504` (`Trial__IsValidThunk`) → `0x004aecc0`
  (`Trial__IsValid`).
- Patch tried: file offset `713408` (VA `0x004aecc0`) =
  `B8 01 00 00 00 C3` (`mov eax,1; ret`).  It did **not** unlock the build.
- Next place to inspect: the registration-state fields at
  `param_1 + 0x324` and `+0x328`, and the registration check around
  `FUN_00529e40` / `FUN_005fceb8`.

Do not assume the crack works.  Either reverse the registration check or
restart per scenario.

---

## 6. Harness usage

Persisted in `tools/oracle/`:

```bash
tools/oracle/run.sh                 # start Xvfb + Wine + game
tools/oracle/capture.py --shot /tmp/oracle.png --out /tmp/content.png --json
tools/oracle/capture.py --port /tmp/port_game.png --json
tools/oracle/compare.py --orig /tmp/oracle.png --port /tmp/port_game.png
tools/oracle/record_animation.py --out /tmp/anim --seconds 2.6 --png
tools/oracle/record_score.py --out /tmp/score --seconds 2.0 --origin 163,177
```

`capture.py` auto-detects the canvas, detects the 9×9 board using the set-3
ball atlas, and counts preview balls.  `compare.py` reports global and regional
mean absolute differences and writes an optional heatmap.

`record_score.py` plans a five-in-a-row and captures a 30 fps XWD burst around
every candidate move, keeping only the burst whose move changes the score.  Use
`--origin 163,177` for the oracle at 1600×1200, or `--origin 0,0` after moving a
port window to the top-left.  Frames are held in memory because `/tmp` is a
small tmpfs; only the final burst is written as PNGs.  `record_animation.py`
does the predictive variant (records the move that will clear a line) and is
useful for fan/dynamite experiments.

Port screenshot command:

```bash
cd /home/archvm/workspace/arcade-lines-port
. tools/build-env.sh
export DISPLAY=:99
XDG_DATA_HOME=/tmp/port-pref ./build/arcade-lines --data assets/original \
  --screenshot /tmp/port_game.bmp --screen game --seed 1
```

`XDG_DATA_HOME` isolates `settings.txt` and `highscores.txt`; without it,
concurrent port processes overwrite each other's settings on shutdown.

Convert BMP to PNG with ImageMagick (`magick /tmp/port_game.bmp /tmp/port_game.png`).

Force a skin by editing:

```text
$XDG_DATA_HOME/arcade-lines-port/arcade-lines/settings.txt
```

`graphics_set=1/2/3` selects Small/Medium/Big.  Back it up before changing.

### Input / bot notes

- Board cell centres at big skin:
  `screen_x = 163 + 333 + 80*col + 40`,
  `screen_y = 177 + 116 + 80*row + 40`.
- Drag: `xdotool mousemove X1 Y1 mousedown 1`, move to target, `mouseup 1`.
  Direct drag works; the game resolves the shortest 4-connected path.
- The planner is now persisted as `tools/oracle/record_score.py`.  It locks a
  target colour and a row of five slots, evicts non-matching balls, places
  matching balls, and records the move that changes the score.  Verified
  clears produced 5 points (six-ball row) and 3 points (five-ball row).
- Menus are native Win32 popups, separate from the game canvas.  Click the
  top-level title once, wait, and verify the popup opened (white pixels in
  `y=55..175`).  If not, click again.  Clicking another top-level title while
  a menu is open only closes the current menu.
- `Escape` closes highscores/statistics.  Force-closing the How To Play modal
  can leave the main window disabled; restart the process for a clean state.

Menu item screen Y positions (window at `-4,-4`, virtual desktop):

- Game: New Game 56, Highscores 76, Reset 96, See Statistics 126,
  Resume 156, Hints 176, Quit 206.
- Game Mode: Kids 56, Easy 76, Regular 96, Regular Lite 116, Difficult 136,
  Pro 156, Custom 186, Time Based 206, Adjust 236.
- Help: How To Play 56, Strategy 76, Detailed 96, About 306.
- Graphics Settings: Graphics Size 56, Style 76; submenu Small 56,
  Medium 76, Big 96.

---

## 7. Ghidra / REA state

Opened binary: `/home/archvm/opt/arcade/installer/app/Arcade Lines.exe`
(original).  Ghidra reported:

- image base `0x00400000`
- 8,704 procedures
- 13,702 defined strings
- 9 segments

35 functions were renamed in the live session.  The full table is in
[08-live-oracle.md](08-live-oracle.md).  **The Ghidra session is ephemeral and
was not saved as a snapshot.**  To rebuild the mapping, reopen the binary and
apply the names from the table, then optionally
`close_binary(snapshot_path=...)`.

Correction: the old table labelled `0x004a2a7c` as
`TFivepGame__ShowScore`.  Its decompilation is a large move/dissolve routine,
not a pure score painter.  Do not reuse that name without confirming the
drawing path.

Useful confirmed names include:

- `0x00517224 TAbstractBoard__Flood`
- `0x00517278 TAbstractBoard__RecursiveFlood`
- `0x0051731c TAbstractBoard__SearchAndDissolveRow`
- `0x00517ed8 TAbstractBoard__DissolveAndCollectBall`
- `0x005181d8 TAbstractBoard__ExplodeColor`
- `0x004eab54 TFivepStatistics__UpdateScore`
- `0x004e77c4 TFivepLevel__InitializeBallFactory`
- `0x004be7c0 TBallFactory__CreateNewBall`
- `0x004188f0 TPaintBucketJoker__Dissolve`
- `0x00419720 TDynamiteBarJoker__Dissolve`
- `0x00419f90 TPropellerJoker__Dissolve`
- `0x00419e44 THourGlassJoker__Dissolve`
- `0x00505730 TFivepGame__CheckTrialAndStart`
- `0x004aecc0 Trial__IsValid`

---

## 8. Port state and exact edit targets

Repository: `/home/archvm/workspace/arcade-lines-port`.

Key files:

| File | Role |
| --- | --- |
| `src/main.cpp` | app, UI, menus, HUD, input |
| `src/game.cpp` | board, matching, scoring, preview queue |
| `src/assets.cpp` | `.als` parser, skin selection |
| `src/assets.h` | `AlsLayout` fields |
| `src/level.cpp` | `.fpl` / level data |

Specific known targets (all P0/P1/P3/P4 items below are now implemented):

1. **Score formatting** — `src/main.cpp` `drawHud()`: `%d`, blue/white
   outlined digits at 0.92× cell, centred on `scorey`.
2. **Preview count** — the factory queue length, capped by the skin's
   `max_preview_size`; no `+1`.
3. **Preview Y** — `py = previewY - cell/2 + i * (cell + gap)`.
4. **Menus** — `src/main.cpp` `mainMenuModel()` matches §4.5.
5. **Window sizing** — `applyWindowSize()` maximises to the usable display and
   centres the frame; the old resize-to-skin path remains only as a fallback.
6. **HUD hotspots** — `src/main.cpp` `buildUI()` adds invisible hotspots over
   the sound/music sprites; `onButton(303/304)` applies and saves.

Animation targets still open:

7. **Fan blow** — slide implemented; capture `TPropellerJoker__Dissolve`
   frames to confirm the curve.
8. **Spawn/plop** — measured: 16 steps, 0.73 s, scale 0.10→1.00.
9. **Dynamite** — 14 fireball frames at the ~45.6 ms engine step (≈0.64 s);
   confirm with a direct capture.
10. **In-game menu bar** — decide whether to add it, add an F10 overlay, or
    document the difference.

Current port command-line options include `--data`, `--screenshot`,
`--screen`, `--moves`, `--seed`, `--mode`, `--path-demo`, `--move-demo`,
`--menu-path`, `--menu-action`, `--selftest`, `--rules-test`.

---

## 9. Definitive implementation order

1. **P0 — HUD (done)**
   - Score plain decimal, blue/white outlined, centred.
   - Preview count = factory queue length (no `+1`).
   - Preview first-ball centring.
   - Sound/music sprite hotspots.
2. **P1 — Menu parity (done)**
   - `Game Mode`, `Style/Blue Star`, `Music`, `Special FX`.
   - Game/Help item order and checked states.
   - `More Games` added; promo/registration items omitted.
3. **P2 — Animations (done for the core loop)**
   - Normal dissolve: shrink + `glitzern2` sparkle.
   - Score popup at the destination.
   - Move speed ≈0.10 s/cell.
   - Spawn/plop 0.73 s, scale 0.10→1.00.
   - Fan-blown balls slide to the line end.
   - Engine step ≈45.6 ms; propeller 5 frames, fireball 14 frames.
   - Still open: a direct fan-blow/fireball capture to confirm the exact slide
     curve and explosion duration.
4. **P3 — Set1/set2 (done for HUD)**
   - Per-set sprite rects are native; removed the double scale.
   - Remaining diff is the background resampling kernel (~0.4 levels).
5. **P4 — Window behaviour (done)**
   - Maximise to the usable display and centre the frame at integer scale.
6. **P5 — Regression (in progress)**
   - Add a screenshot matrix for all skins/screens.
   - Compare static regions with `tools/oracle/compare.py`.
   - Keep dynamic board/preview out of exact pixel tests.

---

## 10. Open questions

- In-game menu bar: original shows it during play; the port shows the menu bar
  only on the main-menu screen.
- Exact fan-blow slide curve and fireball duration (spawn/plop and the spawn
  schedule are measured).
- Crowded-board queue growth beyond 9: the port models leftovers + refill, but
  a direct crowded-board capture would confirm the exact queue length.
- Registration/trial unlock so multiple games and modes can run in one process.
- Exact score-drawing routine and bitmap-font glyph selection.
- Time-mode HUD (time caption, bewell) and undo-count rendering.
- Whether `Style` ever has more than `Blue Star`.
- Why `About Arcade Lines` does not open in the evaluation build.

---

## 11. Context/image budget note

The recon used 29 of 31 chat images.  All conclusions above are recorded as
numbers/coordinates, so the screenshots are not required.  If the chat context
is cleared, start from this document and `08-live-oracle.md`; regenerate any
needed screenshot with `tools/oracle/run.sh` and `capture.py`.
