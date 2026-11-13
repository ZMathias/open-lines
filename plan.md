# Arcade Lines Port — Fidelity and Modernization Plan

Status: in progress. Section 1 (rendering foundation) is complete and tagged
`m5-render`; sections 2 (HUD/feel) and 3 (menu) are implemented in the current
tree.  The menu is a rendered launcher plus an always-visible in-game ribbon,
so a native Win32/macOS menu is optional.  Sections 4–6 (RNG, quality,
release) remain.  This file is the working plan; milestones are tagged in git.

## Goals

1. Reproduce the original Arcade Lines 1.81 look and feel as closely as the
   available assets and binary analysis allow.
2. Keep the port open source and DRM-free. Original art, audio, and levels stay
   in the git-ignored `assets/original/` tree and are read at runtime.
3. Modernize the implementation where it does not change the game: RNG,
   rendering, timing, audio callback, build/test tooling.

## 1. Rendering foundation (complete — `m5-render`)

- [x] Add a `Skin`/`GraphicsSet` abstraction that parses any of the three
      `Blue Star_SetN.als` files and selects the matching size set.
- [x] Default to set3 (1273x890, 80px cells) for crisp native-resolution
      gameplay; fall back to set2/set1 when the assets or display require it.
- [x] Load `bluestar_set3_balls.tga`, `bluestar_set3_alphas.tga`,
      `bluestar_set3_background.tga`, and the set3 font atlas.
- [x] Replace the hard-coded alpha/`maskCell` table with the `.als`
      `dibcollection` and `alphacollection` rectangles and alpha masks.
- [x] Render the game into a native-size render target, then present it with
      integer scaling and nearest-neighbour filtering.
- [x] Draw pieces and preview balls at 100% cell size (not 0.80/0.75).
- [x] Pre-scale the set3 background once for set1/set2 instead of resampling
      every frame.
- [x] Keep the current menu/settings screens at 578x404 until step 3 replaces
      the menu.

Acceptance: a game screenshot at 1273x890 has no bilinear blur, ball pixels
match the atlas 1:1, and the HUD captions/numbers use the `.als` coordinates.

Verified with `--screenshot` on all three sets: set1 578x404, set2 913x638,
set3 1273x890. An offscreen 1024x768 display selects set2 automatically, and
a data directory with a set3 `.als` but missing set3 ball atlas falls back to
set2. Pixel checks: background-only pixels match the decoded sheet exactly,
all 81 board cells match their atlas sprites 1:1, and the score/time captions,
title, and buttons land exactly on their `.als` rectangles.

## 2. Gameplay HUD and feel

- [x] Draw the set3 background at 1:1.
- [ ] Draw the exact `.als` HUD: score caption + number, preview caption +
      balls, time caption + number, time bewell, undo caption/count, sound and
      music buttons, title.
- [x] Remove the modern `Undo`, `Pause`, `Menu`, `SFX`, and `Music` buttons.
- [ ] Use the original sound/music button sprites as clickable hotspots and
      keep keyboard shortcuts.
- [x] Use `set3_empty` and `set3_emptyhigh` for the board and path highlight.
- [ ] Add the 14-frame explosion animation and a sliding fan blow.
- [ ] Match plop/move animation timing to the `.als` animations where possible.
- [x] Centre preview balls on `previewX` instead of using it as a left edge.
- [x] Resolve matches only when the moving ball reaches its destination; the
      row stays on the board for the whole move animation.

## 3. Menu (complete — `m6-menu`)

- [x] Replace the dark-panel menu with the original `TMainForm` composition:
      650x490 black window, 400x240 splash, and the DFM menu bar.
- [x] Implement the exact menu captions/shortcuts: `Game`, `Game Difficulty`,
      `Graphics Settings`, `Sound Volume`, `Help`.
- [x] Remove the invented `Select Mode` screen; mode selection is the
      `Game Difficulty` submenu.
- [x] Omit trial/DRM/promotional items because the project is DRM-free.
- [x] Move port-only settings (fullscreen, colorblind, reduced motion) into a
      separate `Port Settings` dialog so the main menu stays faithful.
- [x] Note: the original menu bar is native Windows; on Linux we match the
      layout/captions and use a metrically close open font.

The menu tree is data-driven in `src/main.cpp` and transcribed from the
`TMainForm` DFM. `Graphics Size` reloads the selected skin at runtime, and
`Game Difficulty` maps `Classic` to the shipped Regular Light Edition level.
`Autosave Game`, `Show Hints During Game`, and `Adjust Custom Level` are
present for layout fidelity; their deeper behaviour is still approximate.

## 4. RNG

- [ ] Replace `std::mt19937` with xoshiro256** (or PCG64) in `src/rng.h`.
- [ ] Seed from OS entropy (`std::random_device`) mixed with a high-resolution
      clock and process ID; keep a deterministic `seed(uint64_t)` path.
- [ ] Replace `std::uniform_int_distribution` with a custom bounded draw so
      sequences are identical across standard libraries.
- [ ] Store the 32-byte RNG state in undo snapshots.
- [ ] Add tests: same seed -> identical games; different entropy seeds differ.

## 5. Implementation quality

- [ ] Audio callback: preallocate mix buffers and remove allocations/mutex
      from the real-time callback.
- [ ] Path preview: use fixed 9x9 arrays and a reusable BFS buffer.
- [ ] Cache sprite pointers instead of building strings/map lookups per frame.
- [ ] Use `SDL_GetPerformanceCounter` and a fixed timestep for game logic.
- [ ] Makefile: add `-MMD -MP` dependency tracking and a `make test` target.
- [ ] CMake/CTest and CI: run `--rules-test` and `--selftest` on all platforms.
- [ ] Split `main.cpp` into `app`, `render`, `hud`, `menu`, and `skin` units.

## 6. Verification and milestones

- [ ] Screenshots: menu, mode select, gameplay, settings, highscores, help,
      time mode.
- [ ] `--rules-test`: scoring, specials, fan one-ball/first-direction/no-room,
      RNG reproducibility.
- [ ] `--selftest`: passes with set1 and set3.
- [ ] Commit and tag the pass, e.g. `m5-fidelity`.

## Known limits

- The original menu bar is drawn by Windows; exact native font rendering is
  not portable. The game canvas can be pixel-accurate.
- The fan's trigger is inferred from `TPropellerJoker__Dissolve` and the
  dissolve path; the visible behaviour is reproduced, but the exact animation
  callback is not fully traced.
- `languages.rc` is still encoded; menu strings are transcribed from the DFM.
- No live original-game capture is available locally; comparisons use the
  original assets, DFM resources, and binary analysis.
