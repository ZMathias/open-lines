# 07 - Open questions and verification backlog

This chapter is deliberately honest about what is still approximate. Each item
names the evidence needed and the place in the port that would change.

## High priority

### Fan trigger (resolved)

`TPropellerJoker__ProcessAction` (`0x00419f90`) lives at vtable `+0x50` on
`TPropellerJoker` (`0x00697df4`); its `+0x48` (`Dissolve`) slot is
`TBall__DissolveNoop` (`0x0041bef0`).  Rather than firing on row dissolve,
`TFivepGame__StepTurnState` (`0x0049d948`) invokes
`TFivepGame__ProcessPropellers` (`0x004a3b24`) **on every turn** in states `6`
(post-spawn) and `7` (post-move).

`ProcessPropellers` iterates board cells via `0x00518464`, calls `+0x50` on
each ball, and yields (`return 1`) per blown ball so the `TMovingMotor`
(`"pushmotor"`) slide finishes before continuing; when all cells finish, states
`6` and `7` re-check lines via `TFivepGame__ResolveDissolveAndScore`
(`0x004a2a7c`).  Inside `0x00419f90`, `TAbstractBoardField__NextAxis` (`0x00425234` →
`0x00425ff4` `0 -> 4 -> 1 -> 5 -> -1`) scans orthogonal axes (`N/S` then
`W/E`) and never checks diagonals.  On the board,
`TPropellerJoker__GetMaxInstancesOnBoard` (`0x004df624`, `+0x54`) caps fans at
`2` via `TBallFactory__CreateNewBall` (`0x004be7c0`).

*Port status (resolved):* `src/game.cpp` now implements the per-turn orthogonal
`ProcessPropellers` pass across `PostMovePropellers` and `PostSpawnPropellers`.

### Dynamite row balls (resolved)

`TDynamiteBarJoker__Dissolve` (`0x00419720`) calls
`TAbstractBoard__ExplodeColor` (`0x005181d8`) with the row's
most-frequent colour and state `6`.  Because `TAbstractBoard__SearchAndDissolveRow`
(`0x0051731c` @ `0x00517a31`) already set the dissolved row's balls to state `2`
(shrink dissolve) and `ExplodeColor` (`0x005182c5`) checks `ball->state == 0`,
only non-row matching regular and two-colour balls explode while row balls
shrink-dissolve.  The port matches this and verifies 2 explosions + 5 dissolves
in `--rules-test`.

### Combo persistence (resolved)

`TFivepStatistics::UpdateScore` (`0x004eab54`) walks every dissolved structure,
sums each structure's base score into one accumulator, and only then applies
the combo multiplier:

```text
total = sum(baseScore(structure))
total *= [statistics + 0x1e4]     // combocounter
[statistics + 0x1dc] += total     // currentscore
```

So the multiplier is **per move, not per row**: clearing two rows in one move
gives `(row1 + row2) * 2`, not `row1 * 1 + row2 * 2`.  The port already models
this.  The time-mode bonus is added after the multiplier:

```text
timeTable[min(totalBallsDissolved, 9)]
comboTable[min(combocounter, 7)]  // only when combocounter > 1
```

The tables have at least 10 and 8 entries; the caps are index 9 and 7.  The
port uses the same caps.  The streak reset and combo histogram recording are
also now verified in `TFivepStatistics__EndMove` (`0x004c0340`) and
`TFivepStatistics__RecordRowLengths` (`0x004c0bd4`): `RecordRowLengths` sets
`comboClearedThisMove = 1` (`+0x1ec`), and `EndMove` records `comboHist[combo]`
only when a non-clearing move ends a `combo > 1` streak
(`comboClearedThisMove == 0 && 1 < combo`), then resets `combo` (`+0x1e4`) to `0`.

### Time bonus indexing

`UpdateScore` adds `timeTable[totalBallsDissolved]` and
`comboTable[comboCounter]`. The port uses the tables recovered from
`0x0069e634` and `0x0069e65c`:

```text
time  = [0,0,0,0,0,0,4,9,15,25]
combo = [0,0,4,9,15,25,35,50]
```

Resolved: `UpdateScore` clamps `totalBallsDissolved` to 9 and `combocounter`
to 7 (`min(index, last)`), matching the port.  A live time-mode score sequence
would still be a nice confirmation, but the code path is unambiguous.

### RNG sequence

The original uses the compiler runtime's 32-bit LCG (`FUN_0042f8d0` ->
`FUN_0060d7e4`):

```text
state = state * 0x015A4E35 + 1      (mod 2^32)
rand() = (state >> 16) & 0x7FFF
```

`srand` (`FUN_0060d7b8`) stores the seed and advances once. The port upgrades this
primitive to 64-bit `xoshiro256**` (`GameRng` in `src/game.h`) with unbiased
bounded draws to eliminate 32-bit LCG lattice correlation and modulo bias, while
saving all 256 bits of RNG state (`ALGAME 6`, with legacy `ALGAME 3`–`5` fallback)
and seeding once from OS entropy at process start (`--seed` remains deterministic).

## Medium priority

### Paint-bucket colour and two-colour repaint (resolved)

`TFivepLevel__RandomBallColor` returns `random() % (regularColors - 1)`. The
port uses that. `TPaintBucketJoker__RepaintNeighbors` (`0x0041979c`) checks
`TColoredBall__IsColored` (`0x0041bed4`, returning `1` for both
`TSimpleColoredBall` and `TTwoColorBall`), dynamically casts (`0x00607378`) to
`TColoredBall*`, writes only `+0x1e8` (`color`), leaves `+0x1f0` (`secondcolor`,
returned by `TTwoColorBall` vtable `+0x5c` `0x004dfeac`) untouched, and calls
`0x004bdc14(ball + 0x134)`. That helper invokes `(ball + 0x134)->vtable[+0x08]`
(`0x004140a0` via thunk `0x004dff0d`), which calls
`TFivepBlitAnimatorFactory__CreateSimpleColoredBallBlitter` (`0x004c4180`) and
pushes the new blitter onto `TBlitQueue` (`0x00452f84` → `0x00489bc0`, swapped
in by `TBlitQueue::Step` `0x0048a45c`).

Inside `0x004c4180`, only `(1,3)` → `twocolorbluewhite`, `(2,6)` →
`twocolorredorange`, and `(5,4)` → `twocolorgreenyellow` select two-colour
sprites; any other `(color1, color2)` pair falls back to the solid
`regular[color1]` sprite, even though `TColoredBall__FitsTogetherWith`
(`0x00417df4`), `TDissolvedStructure__GetMostFrequentColor` (`0x004c1f60`), and
`TAbstractBoard__ExplodeColor` (`0x005181d8`) still read `+0x1f0` (`color2`).
The port keeps the original `+0x1e8`-only mutation and matching/dynamite rules
in `Game::paintBucketSetState()` (`src/game.cpp`), and updates
`BoardRenderer` (`src/board_renderer.cpp`) so `pieceSprite()` matches
`0x004c4180` while `drawPiece()` dynamically composites a 4-quadrant ball
(`color` in TL/BR, `color2` in TR/BL) for non-canonical distinct pairs and draws
`regular[color]` when `color == color2`.

### Most-frequent-colour tie-breaking (resolved)

`TDissolvedStructure::GetMostFrequentColor` (`0x004c1f60`) counts both colours
of every ball in a 100-entry table and scans indices 0..99, keeping the first
strict maximum.  The tie-break is therefore the **lowest colour index**.  The
port's `getMostFrequentColor` uses the same first-maximum rule.

### Row colour with multiple candidate colours (resolved)

A run of two-colour balls can be compatible with two colours.  The original
stores the row colour from the first base-colour ball it sees.  The port's
anchored model uses the anchor ball, which is that first base-colour ball for
a valid run.  A run with two different base colours is not a valid row, so the
two models agree on every dissolving structure.

### Score table beyond 16 (resolved)

The formula is `3 + 2 + … + (size - 4)`.  The port extends it by 13 points per
extra ball.  The original loop is the same formula, so this is safe.

### Undo

The original parses `startundo` and `currentundo` (`TFivepLevel + 0x130` / `+0x158`)
and resets `+0x158 = +0x130` in `ResetSpawnSchedule` (`0x004e4200`), while
`TMAINFORM.MainMenu1` and the gameplay loop have no runtime Undo handler reading
or decrementing `+0x158`.  The port implements Undo (`Ctrl+Z` / `Game > Undo`),
restoring board, score, combo, time, preview, schedule, RNG state, time
accumulator, and `gameOver_`, and `Game::canUndo()` enables undo only when the
undo stack is non-empty and `undoLeft_ > 0` during active play.  `--rules-test`
covers the port's bookkeeping: moves snapshot only while `undoLeft_ > 0`
(up to 256 states), a successful undo consumes one count, an empty stack or
zero-undo mode rejects undo cleanly, and failed undos consume nothing.

**No visible undo HUD (resolved).**  `Blue Star_Set3.als` still contains
`set3_undocaption0x/y = 80,669` and `set3_undobewellx/y = 37,643`, but the
resources contain no `undocaption` or `undobewell` bitmap, and the 1.81
executable has no `undocaption` string and no xref to one.  Only `startundo`
and `currentundo` appear, in level parsing.  The keys are legacy data from an
earlier layout; the port parses them for completeness but draws no undo
caption.  Undo remains keyboard-only (Ctrl+Z) with the count in the saved
session.

### Game over

The original ends the game when the board is full. The port also ends when the
board is full. It does not check “no legal moves”, which the original does not
appear to do either.

The port now reproduces the `TGameOverForm` modal from the original runtime
bitmap and DFM geometry.  The exact OK → highscore-name-entry → highscore-list
flow is still simplified: the port inserts an anonymous top-ten score when
the game ends, OK dismisses the modal to the finished board, and More
Statistics opens the statistics screen.  A real oracle game cannot currently
be started in either install (Game > New Game immediately shows Game Over),
so the score/name-entry path remains unverified.

### Highscores and statistics

The original stores local highscores and detailed statistics in a binary
format. The port's statistics screen now reproduces the general tab's fields
(highest-scoring move, longest row, biggest combo, averages, totals) from
in-memory counters, including undo and resume.  In the original binary,
`TFivepStatistics__EndMove` (`0x004c0340`) increments `comboHist[combo]` only
when a non-clearing move ends a `combo > 1` streak (`comboClearedThisMove == 0
&& 1 < combo`), and `TFivepStatistics__PopulateStatisticsForm` (`0x004eafc8`)
formats the combo chart X labels as `"<n> x"` (`0x0069f4d5`). The highscores screen now
reproduces the `THighScoreForm` two-pane layout with local name/date/points
rows, difficulty radios, and the month/all-time filter. Scores are stored as
`mode, score, name, date` in a tab-separated text file; the old `mode score`
format still loads. The internet list and upload path are intentionally
offline, and the full highscore-name-entry submission form is not used. See
[11 - DFM resources](11-dfm-resources.md) for the exact form layout.

### Autosave

The original automatically saves the current game on exit and resumes it.
The port implements autosave/resume through `session.txt` (atomic write,
half-finished moves rejected, settings and highscores stored alongside it).

## Low priority

### `languages.rc` (resolved)

The localized string table is `mode=enc`: custom-base64 + Blowfish-ECB with the
48-character key at `0x006a2765`.  It has been decoded; the exact runtime menu
captions and the id mapping are in
[11 - DFM resources](11-dfm-resources.md).  The port uses those English
strings, including `Game Mode`, `Regular Lite Edition`, `Style`, `Standard`,
and the `Music` / `Special FX` volume submenus.

### DFM resources

The VCL forms (menu, game over, statistics, highscores, custom mode) are
`RT_RCDATA` resources inside the executable.  They have been extracted and
decoded; see [11 - DFM resources](11-dfm-resources.md) for the resource table,
the exact main-menu captions, and the game-over/statistics/highscore control
layouts.  The port matches the top-level menu captions and difficulty names.
The game-over form now uses its runtime 320x119 bitmap and DFM geometry; the
statistics charts and the highscore list view remain reconstructions.

### Custom mode ranges

The custom mode dialog's ranges and defaults are in the DFM/resources. The
port uses the `reslev6` values as a starting point.

### Trial gating

The trial build locks some modes and pieces. The shipped install is the full
version, so the port does not implement trial gating. The `.fpt` templates and
the registration checks are documented but not reproduced.

### Magnet

`TMagnetJoker` is dead content in 1.81. It has a class and a blitter but is
never added to the factory. The port does not spawn it. If a later version
uses it, the class is ready to be wired up.

### Audio mixing

The event mapping is recovered, but the original's BASS volume, overlapping
sound behaviour, music loop point, and fade are not measured. The port uses a
simple mixer.

### Platform and packaging

The port builds on Linux with SDL3. Windows MSVC, macOS, Wayland/X11 testing,
CI, AppImage/Flatpak, Windows zip/installer, and macOS dmg are still to do.

## Verification harness

The headless self-test (`--selftest`) checks:

- every mode starts and plays thousands of random moves;
- the pathfinder returns orthogonal, empty-cell routes;
- scores, undo counts, and timers stay non-negative;
- special pieces have valid colours and multipliers;
- fans are immovable.

The next layer should be golden tests with fixed boards and expected scores,
time bonuses, and cascade results. Those tests are the fastest way to catch a
regression in the rules above.
