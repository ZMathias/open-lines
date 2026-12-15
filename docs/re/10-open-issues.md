# 10 - Open issues for the next investigation session

This chapter is the starting point for the next session.  It records four
user-reported defects with the current code paths, the evidence gathered so
far, and concrete investigation paths.  It is intentionally separate from
[08 - Live oracle](08-live-oracle.md) and [09 - Session handoff](09-session-handoff.md),
which describe the verified 1.81 behaviour and the implemented port state.

Current committed baseline: `616fdff`
(`fix: audio, SFX, pixel alignment, and menu chrome`), plus the rendered
launcher/ribbon work.  `assets/original/` and `build/` are intentionally
untracked.

> **Status:** the four defects below were fixed at `616fdff`.  They are kept as
> a record of the investigation, not as an active task list.  The remaining
> work is tracked in [07 - Open questions](07-open-questions.md), the audio and
> DPI verification gaps, and the release/quality backlog.

---

## 0. Quick start

```bash
cd /home/archvm/workspace/arcade-lines-port
git log --oneline -3
. tools/build-env.sh
cmake --build build -j
./run-local.sh                 # uses build/arcade-lines + assets/original
```

The original oracle (when needed):

```bash
. tools/oracle/env.sh
tools/oracle/run.sh
# capture / compare:
tools/oracle/capture.py --shot /tmp/oracle.png --out /tmp/oracle-content.png --json
tools/oracle/compare.py --orig /tmp/oracle.png --port /tmp/port_game.png
```

Use `XDG_DATA_HOME=/tmp/port-pref` when running the port in tests.  Otherwise
concurrent port runs overwrite `~/.local/share/arcade-lines-port/arcade-lines/settings.txt`
on shutdown.

---

## 1. Soundtrack does not play

### Symptom

The main soundtrack (`sound/Cosmic.XM`) is silent.  Ball sound effects are
audible, so the audio device and mixer callback are working; this is not a
"no audio device" failure.

### Current code

* `src/assets.cpp:731` - `musicData_ = readBytes(dir + "/sound/Cosmic.XM");`
  The file exists and is a valid FastTracker II module
  (`file assets/original/sound/Cosmic.XM`).
* `src/audio.cpp:13-33` - `Audio::init()`:
  - opens `SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, ...)`;
  - **returns false immediately if the stream fails**, before loading music;
  - constructs `openmpt::module(assets.musicData())` inside a `try` and silently
    resets `music_` on any exception;
  - calls `SDL_ResumeAudioStreamDevice(stream_)`.
* `src/audio.cpp:66-75` - `Audio::mix()` adds `music_->read_interleaved_stereo(...) * musicVolume_`.
* `src/main.cpp:550` - `applySettings()` sets
  `audio_.setMusicVolume(musicOn_ ? musicVolume_ : 0.0f)`.
* `src/main.cpp:519-523` - `loadSettings()` reads `music_on`, `music_volume`.
* `src/main.cpp:425` - the `--mute` CLI forces `musicOn_ = false`.

### Likely causes, in order

1. **`music_on=0` or `music_volume=0` in the settings file.**  The current
   test settings file on this machine has `music_on=0` and `sfx_on=0` from
   earlier interactive tests.  Check:
   ```bash
   cat ~/.local/share/arcade-lines-port/arcade-lines/settings.txt
   ```
   The port's defaults are `music_on=1`, `music_volume=0.40`, but a stale file
   overrides them.  Try `XDG_DATA_HOME=/tmp/port-pref ./run-local.sh` for a
   clean default.
2. **`musicData_` is empty** because `assets_.load()` fell back to placeholder
   art or the data dir is wrong.  Check `assets_.hasOriginalArt()` and
   `musicData().size()` (879,192 bytes expected).
3. **`openmpt::module` construction throws** (unsupported/corrupt module, ABI
   mismatch, missing libopenmpt runtime).  The exception is swallowed, so the
   only symptom is silence.  Add logging.
4. **The stream is opened but music is not being pulled** because `music_` is
   null or `musicVolume_` is 0.  SFX prove the callback runs.
5. **Audio device failure** would silence SFX too, so it is unlikely for this
   report.  Under headless Xvfb/ALSA it does happen; see §5.

### Investigation path

1. Add a temporary/permanent diagnostic behind `ARCADELINES_DEBUG_AUDIO=1`:
   - audio device opened or failed (and `SDL_GetError()`);
   - `assets.musicData().size()`;
   - `openmpt::module` construction success/failure and exception text;
   - `musicVolume_`, `sfxVolume_`, `musicOn_`, `hasMusic()`;
   - the first non-zero `read_interleaved_stereo` frame count.
2. Run with a clean `XDG_DATA_HOME` and with the user's settings file, and
   compare.
3. Test `Cosmic.XM` independently with a tiny libopenmpt loader or
   `openmpt123` (not currently in the prefix) to rule out a decoder problem.
4. Check `ldd build/arcade-lines` and the runtime `libopenmpt.so.0` version.
5. If the module loads but is silent, verify `set_repeat_count(-1)` and the
   sample rate; try `music_->set_sample_rate(48000)` before reading, or
   `select_subsong(0)`.

### Likely fix

* Do not return before loading the music module; load it first, then report the
  device failure separately.
* Log the exception instead of swallowing it.
* Ensure `musicOn_` defaults to true and a non-zero volume on a fresh install;
  consider ignoring a zero volume unless the user explicitly muted.
* If the module is valid and the device works, the current mixer path should
  play; the diagnostic will isolate the remaining cause.

---

## 2. Ball sound effects play far too often

### Symptom

The ball "plop" is heard repeatedly, including when selecting a ball and when
moving it.  From the original, the ball sound is only played when balls
**appear**, and a reverse/removal sound when balls **disappear**.

### Current triggers

* `src/main.cpp:863` - `handleBoardClick()` plays `plop` when a movable ball is
  **selected**.
* `src/game.cpp:637` - `Game::move()` pushes `Event::Move`.
* `src/main.cpp:677` - `handleGameEvents()` maps `Event::Move` to `plop`.
  A single move therefore plays **two** plops (selection + move).
* `src/game.cpp:579` - `Game::resolveMatches()` pushes one `Event::Clear` per
  resolve pass.
* `src/main.cpp:678` - `Event::Clear` maps to `plop_away` (the likely reverse /
  removal sound).
* Spawn/plop animations (`Game::placeOnRandomEmpty`, `spawnFromQueue`) do **not**
  play a sound at all.

### Original behaviour to confirm

The user's live observation is the strongest evidence:

* ball appears / plops in → `plop` (forward);
* ball disappears / dissolves → `plop_away` (reverse or a different removal
  effect);
* selecting or moving a ball → no ball sound (or a different, much quieter UI
  sound).

### Investigation path

1. Search the original binary for the sound file names and xrefs:
   `plop`, `plop_away`, `explode`, `combo`, etc.  The original uses BASS
   (`bass.dll`); look for `BASS_SampleLoad`/`BASS_ChannelPlay` wrappers and the
   call sites in `TBallFactory::InjectBalls`, `TBall::Dissolve`,
   `TAbstractBoard__DissolveAndCollectBall`, and the move code.
2. Capture the original with audio (not headless) and note which action plays
   which sample.  Under Wine the audio device may need PulseAudio/PipeWire.
3. Verified binary audio dispatch:
   - `TFivepGame__InjectBalls` (`0x004aa360`) → `plop.ogg`;
   - `TFivepGame__ResolveDissolveAndScore` (`0x004a2a7c`) → `explode.ogg` OR
     `plop_away.ogg` (mutually exclusive per clear pass), plus `combo.ogg` if
     `combo > 1`;
   - `TPropellerJoker__ProcessAction` (`0x00419f90`) → `fan.ogg`;
   - `TFivepGame__OnTimerTick` (`0x004a1238`) → `timeout.ogg` once per second
     while `timeLeft < 11`;
   - move/selection → silent (`error.ogg` only on invalid moves).
4. Check whether the original plays a sound for the start-ball plop, for fan
   blows, and for bucket/dynamite/hourglass dissolves.

### Likely fix

* Remove the selection `plop` at `src/main.cpp:863`.
* Remove or repurpose `Event::Move`; do not play `plop` on every move.
* Add a spawn event/sound when `placeOnRandomEmpty`/`spawnFromQueue` adds a ball
  (once per ball or once per batch - confirm with the oracle).
* Keep `plop_away` for dissolves, but confirm the granularity.
* Keep special sounds (`explode`, `fan`, `hourglass`, `splash`, `combo`) as
  separate events.

---

## 3. Rendering: 1px column drift and pixelated green-ball edges

### Symptom

Some board columns are off by one pixel; some balls (especially green) have
pixelated/aliased edges while others look clean.

### Strong hypothesis: half-pixel frame offset

`src/main.cpp:191-202` - `computeViewTransform()` centres the frame with:

```cpp
t.ox = (float(outW) - float(w) * t.scale) * 0.5f;
t.oy = (float(outH) - float(h) * t.scale) * 0.5f;
```

At 1600×1200 with the set3 frame (1273×890):

```text
ox = (1600 - 1273) / 2 = 163.5
oy = (1200 - 890) / 2 = 155.0
```

`src/main.cpp:2079-2097` - `presentFrame()` draws the frame texture at that
fractional destination.  The frame texture uses `SDL_SCALEMODE_NEAREST`
(`ensureFrame()`), so a half-pixel offset can duplicate/drop a source column.
The original’s content starts at integer x=163 at 1600×1200; the port’s
`163.5` is a plausible cause of “some columns drift by one pixel”.

The same happens at 1920×1080 (`ox=323.5`) and 2560×1440 (`ox=643.5`), because
the set3 width is odd.

### Other rendering suspects

* `src/main.cpp:1103-1104` - `drawPiece()`:
  ```cpp
  const float ox = x + (cell - w) * 0.5f;
  const float oy = y + (cell - w) * 0.5f;
  ```
  At rest `w == cell`, so these are integers.  During the 0.73 s plop they are
  fractional; that is expected, but the texture scale mode should remain
  `NEAREST` for pixel art.
* `src/assets.cpp:649` - the ball atlas is created with the default
  `SDL_SCALEMODE_NEAREST`; the background sheet uses `SDL_SCALEMODE_LINEAR`
  (`src/assets.cpp:666`).  Verify that the ball texture was not switched to
  linear anywhere.
* The ball atlas and alpha mask are **JPEG** files
  (`bluestar_set3_balls.tga` is a 480×560 JPEG; the alpha mask is a 720×160
  JPEG).  Green is a high-chroma colour and can show JPEG chroma subsampling
  more than other balls.  Compare a green-ball crop from the port with the same
  crop from the oracle at 1:1.
* All regular balls use the same `set3_ballmask.jpg` alpha; a green-specific
  alpha bug is unlikely, but check the sprite/alpha rect mapping for
  `set3_green.jpg` (`400,0,480,80`) and the generic mask.
* `src/assets.cpp:655-666` - the set3 background is 1:1; set1/set2 are
  bilinearly resized.  If the report is from set1/set2, the resampling kernel
  is a separate source of softness.

### Investigation path

1. Fix the half-pixel offset first (see below) and re-check the column drift.
2. Capture the port and oracle at 1600×1200 with a deterministic board and
   compare a green ball’s 80×80 crop pixel-by-pixel.  Use
   `tools/oracle/compare.py` with a tight region, or a small Python crop diff.
3. Check `SDL_GetTextureScaleMode` / the `makeTexture` call for the ball atlas.
4. Test with the window at an integer position/size (e.g., 1273×890 exactly) to
   separate frame-transform drift from sprite/atlas issues.
5. Inspect the green JPEG crop and the alpha mask; compare the port’s RGBA
   `ballOut` with the raw JPEG pixels.

### Likely fix

* Snap the frame origin to integers in `computeViewTransform()`:
  ```cpp
  t.ox = std::floor((float(outW) - float(w) * t.scale) * 0.5f);
  t.oy = std::floor((float(outH) - float(h) * t.scale) * 0.5f);
  ```
  This matches the original’s integer centring (163, 323, 643 at the tested
  widths) and should remove the column drift.
* Keep `NEAREST` for the frame and ball atlas; keep `LINEAR` only for the
  scaled set1/set2 background.
* If green edges remain, compare the raw atlas crop; if the port is copying the
  JPEG exactly, the remaining difference is the original’s own JPEG artifact
  and should not be “fixed” by filtering.

---

## 4. Custom Win95 menu bar and ugly escape/pause menu

> **Resolution:** the Win95 chrome was removed at `616fdff`; the current UI is
> a rendered 44 px ribbon above the untouched canvas plus a launcher.  Native
> Win32/macOS menus are dropped by request; the rendered ribbon is the only
> menu surface on every platform.

### Symptom

The port has a custom-drawn menu bar that imitates an old Windows toolbar
(grey `212,208,200`, blue `49,106,197` highlight) and an escape/pause overlay
with low-resolution custom buttons (`Resume`, `Settings`, `Main Menu`).  The
user wants both gone and wants platform-native toolbar/menu items instead.

### Current code

* `src/main.cpp:75` - `mainMenuModel()` defines the custom menu tree
  (`Game`, `Game Mode`, `Graphics Settings`, `Sound Volume`, `More Games`,
  `Help`).
* `src/main.cpp:1598` - `drawMenuBar()` paints the Win95-style bar and custom
  popups.
* `src/main.cpp:1670` - `drawMenu()` draws the splash plus the custom bar.
* `src/main.cpp:1867` - `drawPaused()` draws the `PAUSED` overlay.
* `src/main.cpp:722` - `buildUI()` adds the Paused buttons:
  `Resume`, `Settings`, `Main Menu` (ids 400/401/402).
* `src/main.cpp:1993` - `drawButton()` draws low-resolution rounded rectangles
  and TTF text.
* `src/main.cpp:2138-2141` - Escape toggles `Screen::Playing` ↔
  `Screen::Paused`.
* `src/main.cpp:794` - `onButton(301)` enters `Screen::Paused`.

### What the original does

The original is a Win32 app with a **native Windows menu bar** (Game, Game
Mode, Graphics Settings, Sound Volume, More Games, Help).  It does not paint a
fake toolbar.  The port’s custom bar is an approximation and should not be
maintained.

### Platform-native options

SDL3 has no cross-platform native menu API, so this needs a small
platform-specific layer:

* **Windows:** obtain the HWND via `SDL_GetWindowProperties()` /
  `SDL_PROP_WINDOW_WIN32_HWND_POINTER`, then use `CreateMenu`,
  `AppendMenu`, `SetMenu`, and `WM_COMMAND`.
* **macOS:** obtain the `NSWindow` via
  `SDL_PROP_WINDOW_COCOA_WINDOW_POINTER`, then build an `NSMenu` / `NSMenuItem`
  hierarchy and set `[NSApp setMainMenu:]`.
* **Linux/X11/Wayland:** no native menu bar in SDL3.  Options:
  - GTK4/GTK3 `GtkPopoverMenuBar` or a header bar, embedded or as a separate
    window;
  - a D-Bus global menu (KDE/GNOME appmenu), which is desktop-dependent;
  - a modern high-DPI in-game toolbar (not Win95 styling) if native menus are
    not available.
* **Cross-platform fallback:** keep a clean, high-DPI in-game menu overlay
  using the UI font at the correct scale, not the custom Win95 chrome.  Remove
  the grey/blue palette and the low-res buttons.

### Scope guidance

* Remove `drawMenuBar()`’s Win95 palette and custom popup drawing.
* Remove the `PAUSED` overlay with `Resume`/`Settings`/`Main Menu` buttons, or
  replace it with a native menu / clean overlay.
* Prune menu entries that do not do anything meaningful for the port
  (`More Games` promotions, `Adjust Custom Game Mode`, `Resume last Game on
  Startup` if not implemented, `Show Hints During Game` if not wired).  The
  user calls the current menu “non-sense”; keep only functional actions.
* The original menu captions/order are documented in
  [08 - Live oracle](08-live-oracle.md#menu-bar-evaluation-build), but the
  *styling* should be native, not a Win95 imitation.
* Keep the existing game canvas and HUD untouched; this is a chrome/UI change,
  not a renderer change.

### Investigation path

1. Decide the target platforms and whether a native menu bar can be implemented
   without a heavy dependency.  Start with the platform the user runs.
2. Prototype the native menu on one platform and map each item to the existing
   `activateMenu(id)` actions.
3. Remove the custom menu/pause code only after the native path works.
4. Keep keyboard shortcuts (`Ctrl+N`, `Ctrl+Q`, `Esc`, `M`, `F1`) as fallbacks.

---

## 5. Environment notes

### Recommended Arch packages (cleanest setup)

Use system packages where possible; the user-space prefix under
`/home/archvm/opt/arcade/root` is only a fallback for this machine.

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

Notes:

* `base-devel` brings `gcc`, `make` and `pkgconf`; `cmake`/`ninja` are the
  build system used by the repo.
* `sdl3`, `sdl3_ttf`, `libopenmpt`, `libvorbis`, `libogg` are the port’s
  runtime/build dependencies.
* `wine` (11.21 in `extra`) runs the 32-bit original; `innoextract` extracts
  the installer.  If your Wine build needs 32-bit host libs, enable the
  `[multilib]` repo and install `lib32-glibc lib32-gcc-libs`.
* `xorg-server-xvfb`, `xorg-xauth`, `xorg-xkbcomp`, `xkeyboard-config`,
  `xdotool`, `imagemagick`, `python-pillow`, `python-numpy` are the oracle
  harness dependencies.
* `alsa-utils` and `pavucontrol` are for audio diagnosis; `ffmpeg` is optional
  for capture/inspection.
* `mesa`/`vulkan-icd-loader` give SDL3 a GPU renderer; the software fallback
  still works.
* `xorg-xprop`/`xorg-xrandr` are optional for display/DPI experiments.
* `noto-fonts`/`ttf-dejavu` are optional fallbacks; the repo ships
  `assets/fonts/NotoSans-Regular.ttf`.
* On a PipeWire desktop, `pipewire`, `pipewire-pulse` and `wireplumber` are
  normally already installed.  On PulseAudio, install `pulseaudio`.

### Other notes

* **Headless audio:** under Xvfb/ALSA, `SDL_OpenAudioDeviceStream` may fail and
  `Audio::init()` returns false.  That silences both music and SFX.  The user’s
  report says SFX play, so use a real audio device for audio work.
* **Settings isolation:** use `XDG_DATA_HOME=/tmp/port-pref` for repeatable
  runs.  The shared settings file is currently
  `~/.local/share/arcade-lines-port/arcade-lines/settings.txt` and may contain
  `music_on=0`, `sfx_on=0` from earlier tests.
* **Display/DPI:** the port now uses the window’s current display and reacts to
  display/scale changes.  See [09 - Session handoff](09-session-handoff.md#41a-dpi-and-multi-monitor).
* **Build:** on this machine `tools/build-env.sh` supplies the user-space
  GCC/CMake/Ninja toolchain.  With the packages above, the normal
  `cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release` works without the
  prefix.  `build/arcade-lines` is the current binary; the root `arcade-lines`
  is stale.
* **Original assets:** `assets/original/` is untracked and copyrighted.  Do not
  commit it.

---

## 6. Suggested order

1. Audio settings + diagnostics; confirm whether music loads and whether the
   settings file is muting it.
2. SFX trigger cleanup: remove selection/move plop, add spawn plop, keep
   `plop_away` for dissolves.
3. Snap the frame origin to integers and re-test the 1px column drift; then
   compare a green-ball crop against the oracle.
4. Replace the custom Win95 menu/pause chrome with native menu/toolbar items
   (or a clean high-DPI fallback), and prune non-functional menu entries.

After each change: rebuild, run `--selftest`, `--rules-test`, and compare the
set3 static regions with `tools/oracle/compare.py` to ensure the pixel-perfect
canvas is not regressed.

---

## 7. Latest pass - matching, jokers, and proportional UI

### 7.1 Line clears with a joker behind a blocker

Reported case: `red / joker / yellow / yellow / yellow / yellow` in one column
did not dissolve.  `TAbstractBoard::SearchAndDissolveRow` (`0x0051731c`) starts
at every ball, so the four yellows anchor the joker and clear.  The port used a
left-to-right maximal-run scan that absorbed the joker into the dead red run.
`Game::collectDissolvedStructures` now performs the anchored walk, deduplicates
identical structures, and requires a coloured anchor (so all-joker rows are
still invalid).  Regression tests cover both orientations and the
"joker does not bridge two unrelated colours" rule.

### 7.2 Joker animations

Mapped from `Blue Star_Set3.als` and the binary:

* spawn plop: 16 steps, scale 100→1000, 0.73 s measured;
* propeller idle: `set3_propeller_active.jpg`, 5 frames, 45.6 ms/frame;
* normal dissolve: only the ball shrinks (22 frames at 30 fps, 0.73 s);
* score gained: a native-size blue/white font digit over the destination ball
  plus `set3_sfx0part1/part2` on `glitzern2` (12+12 steps, additive, rotation
  0→83→166°) at the digit's lower-right, lasting ≈1.09 s.  The sparkle belongs
  to the score popup, not to each dissolved ball;
* dynamite: `set3_explosion0..13`, 14 frames ≈ 0.64 s, one per removed ball;
* propeller push: `TMovingMotor` (`pushmotor`), same 0.10 s/cell constant-speed
  ramp as a normal move;
* paint bucket: 5×5 Chebyshev repaint, first colour only, `random % (colors-1)`,
  then a full re-scan so the repaint can chain.

### 7.3 Score popup

The oracle capture shows a native-size blue/white font digit over the
destination ball for the full 12+12 step glitzern2 sparkle (≈1.09 s).  The
sparkle is attached to the score popup at the digit's lower-right, not to each
dissolving ball.  The port now draws the digit at scale 1.0 (no 0.92 downscale),
keeps it opaque until the last 10 %, and runs the sparkle from the popup timer.
`--screen score` captures this state for visual checks.

### 7.4 Proportional UI

The launcher and modal dialogs use a continuous UI scale
(`min(windowW/650, windowH/490)`) and derive their logical canvas from the
window, so the UI fills the available space instead of sitting in a fixed
650×490 box.  The launcher picks a vertical composition for 4:3 windows and a
two-column splash/actions composition for wide windows; dialog panels, rows,
and buttons are positioned as fractions of the logical canvas.  The UI font
and vector edges are rasterised at the window resolution.

The game canvas is untouched: it keeps native skin size (578×404, 913×638, or
1273×890) and is presented at 1:1, centred below the ribbon, exactly like the
original maximised window.  The ribbon is rendered separately at the display's
UI scale, so it stays crisp at 4K without resampling the board.  `toLogical()`
maps ribbon clicks at the UI scale and board clicks at native coordinates, so
both remain correct.

### 7.5 Native menus

Dropped by request.  The rendered ribbon is the only menu surface on every
platform; no Win32/macOS menu layer will be added.

### 7.6 Persistent original-name mapping

The port now uses the original names for the mapped features:

| Original | Port |
| --- | --- |
| `TDissolvedStructure` | `DissolvedStructure` |
| `SearchAndDissolveRow` | `Game::searchAndDissolveRows` |
| `DissolveAndCollectBall` | `Game::collectDissolvedStructures` |
| `GetMostFrequentColor` | `Game::getMostFrequentColor` |
| `TPaintBucketJoker::SetState` | `Game::paintBucketSetState` |
| `TPropellerJoker::ProcessAction` (`0x00419f90`, `+0x50`) | `Game::propellerDissolve` (port currently fires on dissolve rather than per turn) |
| `TFivepGame::ProcessPropellers` (`0x004a3b24`) | - (per-turn dispatch in `StepTurnState` states 6 & 7) |
| `TFivepLevel::RandomBallColor` | `Game::randomBallColor` |
| `TPropellerJoker` | `PieceKind::Propeller` |
| `TPaintBucketJoker` | `PieceKind::PaintBucket` |

### 7.7 Latest pass - dynamite, combo, tests, timestep

* **Dynamite row balls.** `TDynamiteJoker::Dissolve` (`0x00419720`) calls
  `SetStatusForCertainBallColor` (`0x005181d8`) with the row colour and state
  `6`.  Every ball of that colour is marked, including the row's own balls.
  The port collects the marked cells before removing the structure, explodes
  the structure cells that match, and shrinks only the dynamite itself.
  `--rules-test` asserts six explosions for a four-red-plus-dynamite row.
* **Combo.** `TFivepStatistics::UpdateScore` (`0x004eab54`) sums all structures
  and applies `[statistics + 0x1e4]` once to the move total.  The time-mode
  tables cap at index 9 (balls) and 7 (combo).  The port matches this.
* **Fan and undo tests.** The fan direction order (N/S/NE/SW/E/W/SE/NW, east
  before west), a blocked ball with no room, and undo bookkeeping (moves
  snapshot without consuming, a successful undo consumes one, an empty stack
  consumes nothing) are now covered by `--rules-test`.
* **Fixed timestep.** Logic and animations step at 120 Hz from
  `SDL_GetPerformanceCounter`; rendering is decoupled, and a stalled frame is
  capped at 250 ms.
* **Oracle staging.** The level cache, demo start board, factory-probability
  limitation, and modal-dialog pitfalls are documented in
  [08 - Live oracle](08-live-oracle.md).  The next capture should stage a
  propeller/dynamite from the preview queue on a normal `minimumrowsize=5`
  board.

### 7.8 Verified binary reconciliation (persisted Ghidra database)

All 112 function symbols and 14 vtables in [symbols.json](symbols.json) are now
persisted into `/home/archvm/workspace/arcadelines.gpr` +
`/home/archvm/workspace/arcadelines.rep`, correcting several earlier RE
inferences:

* **Propeller (`TPropellerJoker`, `0x00697df4`).** `+0x48` (`Dissolve`) is
  `TBall__DissolveNoop` (`0x0041bef0`); `+0x50` is
  `TPropellerJoker__ProcessAction` (`0x00419f90`), called **every turn** via
  `TFivepGame__ProcessPropellers` (`0x004a3b24`) inside
  `TFivepGame__StepTurnState` (`0x0049d948`) states `6` and `7`, yielding per
  slide animation and re-checking lines via `0x004a2a7c`.
* **Board cap (`TBallFactory__CreateNewBall`, `0x004be7c0`).** Uses a
  `do ... while (maxOnBoard <= currentCountOnBoard || !trialAllowed)` loop with
  `TAbstractBoard__CountMatchingInstances` (`0x00519680`) and vtable `+0x54`
  (`10000` default at `0x0041b440`, **`2`** for fans at `0x004df624`).
* **Combo histogram (`TFivepStatistics__EndMove`, `0x004c0340`).** Records
  `comboHist[combo]` only when a non-clearing move ends a `combo > 1` streak
  (`comboClearedThisMove == 0 && 1 < combo`); `TFivepStatistics__PopulateStatisticsForm`
  (`0x004eafc8`) formats combo chart X labels as `"<n> x"` (`0x0069f4d5`).
* **Score popup, audio, and settings gate (`TFivepGame__ResolveDissolveAndScore`, `0x004a2a7c`).**
  Popup displays `(deltaScore / combo)` plus `"x<combo>"` when `combo > 1`;
  `explode.ogg` and `plop_away.ogg` are mutually exclusive per clear pass
  (plus `combo.ogg` if `combo > 1`); `score >= 600` (`TFivepGame__GetIntSetting(0x10)`)
  triggers `TPersonalLetter`.
* **Timer tick (`TFivepGame__OnTimerTick`, `0x004a1238`).** Plays
  `timeout.ogg` each second while `timeLeft < 11`, and at `rand() % 3 == 0`
  when idle triggers a `particle` glint on a random colored ball (`0x005182f8`).
