# 07 — Open questions and verification backlog

This chapter is deliberately honest about what is still approximate. Each item
names the evidence needed and the place in the port that would change.

## High priority

### Fan trigger

`TPropellerJoker::Dissolve` (`0x00419f90`) scans N/S/NE/SW/E/W/SE/NW, finds
the first ball with empty space beyond it, and starts a `TMovingMotor` through
`FUN_00419acc` → `FUN_004899d4` (the `pushmotor` instance).  The motor uses the
same constant-speed ramp as a normal ball move, so the port uses the measured
0.10 s/cell and linear interpolation.  The effect lives at vtable `+0x50`, not
the generic dissolve slot `+0x48`; the exact callback that invokes `+0x50`
(animation frame vs board dispatch) is still not traced, but the visible
behaviour and timing now match.

**Next step:** set a breakpoint on `0x00419f90` in the original and dissolve a
fan; inspect the call stack.  A live capture is currently blocked by the level
staging problem documented in
[08 — Live oracle](08-live-oracle.md#oracle-harness-level-cache-and-special-piece-staging):
the built-in factory ignores the XML probability fields, and the auto-start
board is a demo, so the special has to come from the preview queue.

### Dynamite row balls

`TDynamiteJoker::Dissolve` (`0x00419720`) calls
`TAbstractBoard::SetStatusForCertainBallColor` (`0x005181d8`) with the row's
most-frequent colour and state `6`.  The function marks **every** ball of that
colour, including the row's own balls.  State `6` is the fireball state, so the
row balls explode rather than shrink.  The port now collects the marked cells
before removing the structure, explodes the structure cells that match, and
shrinks only the dynamite itself.  The `--rules-test` case checks six
explosions for a four-red-plus-dynamite row with two extra red balls.

**Open:** whether the original also adds the normal shrink effect to the row
balls after the fireball (two overlapping animations).  The board update order
suggests the fireball wins; a live capture would confirm it.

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
port uses the same caps.  The only remaining question is the exact reset point
of `[statistics + 0x1e4]`; the port resets the streak when a move produces no
row, which matches the observed behaviour.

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

`srand` (`FUN_0060d7b8`) stores the seed and advances once. The port now uses
the same generator and seed semantics (`OriginalRng` in `src/game.h`), and the
save file stores the 32-bit state so a resumed game continues the sequence.
The initial seed still comes from the clock, matching the original; a fixed
`setSeed` reproduces a whole game.

## Medium priority

### Paint-bucket colour and two-colour repaint (resolved)

`TFivepLevel__RandomBallColor` returns `random() % (regularColors - 1)`. The
port uses that. `TPaintBucketJoker__SetState` (`0x0041979c`) writes only the
first colour of a two-colour ball (`+0x1e8`), leaving the second (`+0x1f0`).
The port does the same.  The original has no separate handling for the case
where the new first colour equals the second; it keeps drawing the fixed
two-colour sprite, and the port does too.  This is not a port gap.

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

The original's undo restores the board, score, combo, time, preview, and
schedule. The port also stores the RNG state, the sub-second time accumulator,
and the game-over flag, so a redo of the same move produces the same spawns.
`--rules-test` now covers the port's bookkeeping: a move snapshots without
consuming a count, a successful undo consumes one, and an empty stack consumes
nothing.  Whether the original consumes a count on a **failed** undo and
whether undo is allowed after game over are still unverified.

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
in-memory counters, including undo and resume. The highscores screen now
reproduces the `THighScoreForm` two-pane layout with local name/date/points
rows, difficulty radios, and the month/all-time filter. Scores are stored as
`mode, score, name, date` in a tab-separated text file; the old `mode score`
format still loads. The internet list and upload path are intentionally
offline, and the full highscore-name-entry submission form is not used. See
[11 — DFM resources](11-dfm-resources.md) for the exact form layout.

### Autosave

The original automatically saves the current game on exit and resumes it.
The port implements autosave/resume through `session.txt` (atomic write,
half-finished moves rejected, settings and highscores stored alongside it).

## Low priority

### `languages.rc` (resolved)

The localized string table is `mode=enc`: custom-base64 + Blowfish-ECB with the
48-character key at `0x006a2765`.  It has been decoded; the exact runtime menu
captions and the id mapping are in
[11 — DFM resources](11-dfm-resources.md).  The port uses those English
strings, including `Game Mode`, `Regular Lite Edition`, `Style`, `Standard`,
and the `Music` / `Special FX` volume submenus.

### DFM resources

The VCL forms (menu, game over, statistics, highscores, custom mode) are
`RT_RCDATA` resources inside the executable.  They have been extracted and
decoded; see [11 — DFM resources](11-dfm-resources.md) for the resource table,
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
