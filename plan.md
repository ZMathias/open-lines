# Arcade Lines Port - Fidelity and Modernization Plan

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

## 1. Rendering foundation (complete - `m5-render`)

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
- [x] Draw the exact `.als` HUD: score caption + number, preview caption +
      balls, time caption + number, time bewell, sound and music buttons,
      title.  Captions are blitted from the layout sheet at their native
      rectangles; numbers use the bitmap font.  The set3 `.als` still contains
      `undocaption`/`undobewell` keys, but 1.81 has no such bitmap or binary
      string, so no undo caption is drawn.
- [x] Remove the modern `Undo`, `Pause`, `Menu`, `SFX`, and `Music` buttons.
- [x] Use the original sound/music button sprites as clickable hotspots and
      keep keyboard shortcuts.
- [x] Use `set3_empty` and `set3_emptyhigh` for the board and path highlight.
- [x] Add the 14-frame explosion animation and a sliding fan blow.
- [x] Match plop/move animation timing to the `.als` animations where possible.
- [x] Centre preview balls on `previewX` instead of using it as a left edge.
- [x] Resolve matches only when the moving ball reaches its destination; the
      row stays on the board for the whole move animation.
- [x] Replace the game-over overlay with the `TGameOverForm` composition: the
      runtime 320x119 JPEG, proportional 333x268 reference geometry, highest
      scoring move, OK, and More Statistics.  The bitmap is extracted by
      `tools/extract_assets.py` into the git-ignored resources folder.
- [x] Raise the quiet `plop`/`plop_away` effect gains to 0.85; their source
      peaks (~0.30) are roughly half the other effects.
- [x] Reproduce `THighScoreForm`: local name/date/points list, difficulty
      radios, month/all-time filter, and the DFM button strip.  The internet
      pane is visible but offline.

## 3. Menu (complete - `m6-menu`)

- [x] Replace the dark-panel menu with the original `TMainForm` composition:
      splash, mode selector, and the DFM menu bar.  The 650x490 composition is
      now the 4:3 baseline; wide windows switch to a two-column layout.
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

- [x] Reproduce the original generator: the compiler runtime's 32-bit LCG
      (`state = state * 0x015A4E35 + 1`, result `(state >> 16) & 0x7FFF`).
- [x] Match `srand`: store the seed and advance once. Seed from OS entropy at
      process start, as the original seeds from the clock; `setSeed` stays
      deterministic for tests and screenshots.
- [x] Use plain modulo bounded draws (`rand() % n`), matching every original
      call site.
- [x] Store the 32-bit RNG state in undo snapshots and in the save file.
- [x] Tests: known sequence, same seed -> identical start board, save/load
      round trip preserves the sequence.

## 5. Implementation quality

- [x] Audio callback: preallocate mix buffers and remove allocations/mutex
      from the real-time callback.  Play requests now cross a fixed SPSC ring;
      the callback drains into a fixed voice table and mixes in 2048-frame
      chunks with no heap work or locking.
- [x] Path preview: use fixed 9x9 arrays and a reusable BFS buffer.  Hover and
      reachability checks now share scratch arrays on `Game`; `canMove` does
      not build a path vector.
- [x] Cache sprite pointers instead of building strings/map lookups per frame.
      Piece, empty-cell, title, propeller, and explosion sprites are resolved
      once after each graphics-set load.
- [x] Use `SDL_GetPerformanceCounter` and a fixed timestep for game logic.
      Logic and animations now step at 120 Hz; rendering is decoupled, and a
      stalled frame is capped at 250 ms so the accumulator cannot spiral.
- [x] Makefile: add `-MMD -MP` dependency tracking and a `make test` target.
- [x] CMake/CTest and CI: run `--rules-test` and `--selftest` on all platforms.
      CTest registers both headless tests with `SDL_VIDEODRIVER=dummy`.
- [ ] Split `main.cpp` into `app`, `render`, `hud`, `menu`, and `skin` units.

## 6. Verification and milestones

- [x] Screenshots: menu, mode select, gameplay, paused, game over, settings,
      highscores, help, time mode.  `--screenshot --screen ...` covers each
      screen at any display size.
- [x] `--rules-test`: scoring, specials, fan one-ball/first-direction/no-room,
      undo, dynamite row balls, RNG reproducibility, statistics counters and
      undo restore.
- [x] `--rules-test`: RNG reproducibility (after the RNG replacement).
- [x] `--selftest`: passes with set1 and set3.
- [x] Commit and tag the pass.

## Known limits

- The fan slide is now started by the same `TMovingMotor` as a ball move
  (`TPropellerJoker::Dissolve` → `FUN_00419acc`/`FUN_004899d4`), so it uses the
  measured 0.10 s/cell ramp. The exact per-frame motor curve is not extracted.
- `languages.rc` is still encoded; menu strings are transcribed from the DFM.
- Native Win32/macOS menus are intentionally not implemented. The rendered
  ribbon is the only menu surface.
- The highscore internet pane is offline by design.  The `Tname_enter`
  submission form (e-mail/country for the online top ten) is not used; local
  scores get the OS user name and today's date.

## User requests and problems
- Line checking algorithm is weak. Many cases during gameplay reveal a line that should be cleared but is not.
  - Fixed: the search now restarts at every ball like
    `TAbstractBoard::SearchAndDissolveRow`, so a joker next to an incompatible
    ball still completes the coloured run on its other side.
- Interface is brittle and does not adapt to changing screen space. It should be a flexible layout and not a fixed "x" pixel width and height.
  - The launcher and dialogs now use a continuous UI scale and a logical
    canvas derived from the window, so they fill the available space. The
    launcher switches between a vertical 4:3 composition and a two-column
    wide composition; dialogs size their panels and rows proportionally.
    The game canvas remains native and pixel-perfect.
- The menu layout looks okay but rendering is dogshit for the menu. Pixelated and really unflexible. It should take up proportional space not fixed height or width.
  - Addressed by the continuous UI scale and proportional layout; text and
    vector edges are rasterised at the window resolution.  The ribbon spans the
    full window at the UI scale, while the game canvas stays at native skin
    size and is centred below it.
- The exact animations and sound effects played for all jokers must be investigated.
  - Mapped in `docs/re/03-balls-and-specials.md`: plop 16 steps/0.73 s,
    propeller 5-frame loop, glitzern2 dissolve 12+12 steps, dynamite
    14-frame explosion (~0.64 s), fan `pushmotor`.
  - Dynamite now marks **every** ball of the row colour with state 6
    (`SetStatusForCertainBallColor`), so the row balls explode too; the port
    no longer shrinks them.  `--rules-test` asserts six explosions for a
    four-red-plus-dynamite row.
  - Live capture of a fan slide / fireball is still open.  The oracle harness
    notes (registry level cache, demo start board, modal dialogs, factory
    probabilities) are in `docs/re/08-live-oracle.md`; the next attempt should
    stage the special from the preview queue.
- Also rework score rendering
- Ball pop-in and pop-out sound effects are really quiet
  - Fixed: `plop`/`plop_away` source peaks are only ~0.30, and the port was
    attenuating them to 0.20/0.56.  Both now play at 0.85, in line with the
    other effects.
- The game-over screen does not look like the original
  - Fixed: it now uses the extracted runtime `Game Over!` JPEG and the
    `TGameOverForm` label/button geometry, scaled proportionally inside the
    canvas.
