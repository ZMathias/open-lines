# 08 - Live oracle: verified 1.81 behaviour

This chapter records ground truth obtained by running the original Windows
binary headless under Wine/Xvfb and comparing its pixels with the port.  It
supersedes any earlier inference in this book where the two disagree.

Harness: [`tools/oracle/`](../../tools/oracle/README.md).

## Canvas and skin sizes

The original starts maximised and **centres** the selected skin inside the
client area.  It does not resize the window to the skin.

| Skin | Native size | Position at 1600×1200 |
| --- | --- | --- |
| Small (set1) | 578×404 | (511, 421) |
| Medium (set2) | 913×638 | (344, 303) |
| Big (set3) | 1273×890 | (163, 177) |

All three are centred.  The port now maximises to the usable display and centres
the logical frame at integer scale, matching the original.  The original's
client offset is y=177 because it also has OS title and menu bars; the port's
client offset is y=155.

## DPI and multi-monitor

The original is a non-DPI-aware Win32/GDI application.  When it is opened on a
1080p monitor at 100% and then moved to a 1440p monitor with a higher OS scale,
Windows/Wine bitmap-scales the whole window.  The result can be blurry,
oversized, clipped, or re-positioned; that is an OS/Wine artifact, not game
logic, and the port must not reproduce it.

The port now:

* uses `SDL_GetDisplayForWindow()` instead of `SDL_GetPrimaryDisplay()` when
  sizing the window, so dragging it to a secondary monitor no longer snaps it
  back to the primary monitor's bounds;
* handles `SDL_EVENT_WINDOW_DISPLAY_CHANGED`,
  `SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED`,
  `SDL_EVENT_DISPLAY_CONTENT_SCALE_CHANGED`,
  `SDL_EVENT_DISPLAY_USABLE_BOUNDS_CHANGED`, and `SDL_EVENT_WINDOW_SHOWN` by
  re-querying the display and re-centring;
* converts the logical usable bounds to physical pixels with
  `SDL_GetWindowDisplayScale()` before choosing set1/set2/set3, so a high-DPI
  1440p display still gets the native set3 skin;
* keeps the integer-scale policy.  On a 150% 1440p display the skin stays crisp
  at 1× physical pixels instead of being fractional-scaled and blurred; it is
  smaller than the OS-scaled original but never clipped or broken.

Verified window/frame placement:

| Display | Window | Frame position | Frame size |
| --- | --- | --- | --- |
| 1600×1200 | 1600×1200 | (163,155) | 1273×890 |
| 1920×1080 | 1920×1080 | (323,95) | 1273×890 |
| 2560×1440 | 2560×1440 | (643,275) | 1273×890 |

Set `ARCADELINES_DEBUG_DISPLAY=1` to log the display ID, scale, usable bounds,
and computed asset-selection bounds.

## Set-3 pixel comparison

At 1273×890 the port is already very close for static art:

| Region | Mean abs diff | Pixels > 10 |
| --- | ---: | ---: |
| Title | 0.065 | 0.0% |
| Sound/music buttons | 0.045 | 0.0% |
| Preview caption | 0.070 | 0.0% |
| Board grid | identical columns/rows | - |

The board grid lands on exactly the same coordinates.  Most remaining global
difference is dynamic content (balls, preview, score number).

Set1/set2 are much less exact (global mean ≈ 8, right column ≈ 17).  The
original also scales the set-3 sheet for these skins; the difference is in the
resampling/filter path, not the layout.

## Score formatting

The original does **not** zero-pad the score.  A verified move produced:

```text
Score: 5
```

not `000005`.  The digits are also **blue with a thick white outline** and are
drawn at roughly 92% of the font-atlas cell.  `scorey` is the **vertical
centre** of the number, not its top edge: the original "3" spans y=290..330
around `scorey=310` at big size.

The port now formats with `%d`, centres on both axes, and draws the blue fill
plus white outline with `drawBitmapTextOutlined()`.  A verified six-ball row
shows the same `5` in the score box and in the floating score popup.

A pixel check against the live oracle at set3: the original "0" occupies
x=149..177, y=290..330; "3" has the same box; "23" spans x=139..185.  All are
centred on `scorex=162`, `scorey=310`.  The port's "0" box is x=148..176,
y=291..330, i.e. within one pixel.

The combo multiplier uses the LCD font (`set3_lcdfont`, aliased as
`set3_combofont`) below the score.  The original creates that text through the
same transform-animation path as the other HUD counters, so it scales/fades in
instead of swapping.  The port now pops it in over ~0.28 s with a small
overshoot and fades it out when the streak ends.

## Score popup

When a move clears a structure, `TFivepGame__ResolveDissolveAndScore`
(`0x004a2a7c`) shows the points gained as a blue/white bitmap number over the
**destination cell** (the ball that completed the line).  It formats
`(deltaScore / combo)` and appends `"x<combo>"` (using `combofont`) when
`combo > 1`, staying for about 0.75 s and fading.  The port now stores a
`ScorePopup` at the move destination and draws it with the same outlined font.

## Preview column

The preview column **is the ball factory queue**.  Its length is exactly the
number of balls that will be injected on the next clean move.  There is no
`+1` lookahead: `TBallFactory::DrawPreview` walks the queue and stops at the
skin's `max_preview_size` (8 in all shipped `.als` files).

A frozen fresh-game capture confirms **2 balls** in Regular, matching
`i_nextmovenewballs = 2`.  The earlier note that Regular showed 3 was wrong: it
came from a mid-game capture where the queue had accumulated, or from counting
the "Next Balls" caption band as a ball.  Fresh initial counts:

| Mode | Initial preview |
| --- | ---: |
| Kids, Easy, Regular | 2 |
| Difficult, Pro | 4 |
| Regular Lite, Custom, Time Based | 3 |

The queue can grow above the nominal rate when the board is crowded:
`InjectBalls` stops at zero empty cells and leaves the leftovers queued, then
`GenerateBalls` appends the new refill count.  The display is still capped at
`max_preview_size`.

**Vertical origin.**  In the `.als`, `set3_previewy = 195` is the **centre** of
the first ball, not its top edge.  Original centres are 195, 286, 377, …  The
port draws at `previewY - cell/2 + i * (cell + gap)`.

The preview caption and the sound/music buttons are separate per-set sprite
rectangles in the `.als`.  They must be blitted **1:1**, not scaled again by
`backgroundW / 1273`; the per-set rectangles are already the correct native
size (set2 is about 0.72× set3, set1 about 0.45×).  Scaling them again made
every set1/set2 caption and button too small.  With the fix, the set2 button
region is pixel-identical (mean diff 0.06) and the set1/set2 titles/captions
match to within a few tenths of a level.

## Menu bar (evaluation build)

The real menu bar is:

```text
Game | Game Mode | Graphics Settings | Sound Volume | More Games | Help
```

### Game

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

### Game Mode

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

### Graphics Settings

```text
Graphics Size > Small / Medium / ✓ Big
Style         > ✓ Blue Star
```

### Sound Volume

```text
Music      > Off / 10% / 20% / 30% / ✓ 40% / 50% / 60% / 70% / 80% / 90% / Full
Special FX > Off / 10% / 20% / 30% / 40% / 50% / 60% / ✓ 70% / 80% / 90% / Full
```

### More Games

```text
3D Morris
Gemsweeper
```

Promotional/registration menu entries are present in 1.81 but are intentionally
omitted from the port.  The captions/order of the non-promotional items should
still match.

The port now uses this tree, including `More Games`, `Style > Blue Star`,
`Music`, `Special FX`, and the correct Game/Help item order.  The remaining
difference is availability: the original keeps the native menu bar visible
during play, while the port's menu bar lives on the main-menu screen.  This is
documented as an open question rather than silently mixing the two.

### Help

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

`How To Play` is the built-in five-page tutorial.  `Strategy Hints` and
`Detailed Game Rules` are CHM documents opened through `KeyHH.exe`; they fail
under Wine and are not a visual oracle.

## Animation timings

Captured at 30 fps with the XWD recorder
([`tools/oracle/record_score.py`](../../tools/oracle/record_score.py)).

| Phase | Measured | Notes |
| --- | --- | --- |
| Ball path | ≈0.10 s per cell | Six-cell path took ≈0.6 s. The port's old 0.065 s/cell was ~1.5× too fast. |
| Spawn/plop | ≈0.73 s | `.als` `plopping_up`: 16 steps, scale 0.10→1.00. New balls start tiny and grow from the cell centre. |
| Engine step | ≈45.6 ms | 0.73 s / 16 steps. Used for the 5-frame propeller cycle and the 14-frame fireball. |
| Normal dissolve | ≈0.65–0.70 s | Ball shrinks while the `glitzern2` sparkle plays. |
| Sparkle | ≈0.6 s | `.als` `set3_sfx0part1/part2`: 12 steps, scale 0.231→1.0→0.231, rotation 0→83→166°, additive. |
| Score popup | ≈0.75–0.80 s | Blue/white number over the destination cell. |
| Fan blow | slides to line end | `TPropellerJoker__ProcessAction` (`0x00419f90`, `+0x50`) runs per turn via `TFivepGame__ProcessPropellers` (`0x004a3b24`) in `TFivepGame__StepTurnState` (`0x0049d948`) states 6 & 7, calling `TBall__BlowToField` (`0x00419acc`). |
| Dynamite | 14-frame fireball | `set3_explosion0..13`; normal clears do **not** use these frames. ~0.64 s at the 45.6 ms step. |

The port now draws a shrinking ball plus two additive sparkle phases for normal
clears, keeps the 14 explosion frames for dynamite, shows a score popup at the
move destination, and slides fan-blown balls to their destination.  Spawn/plop
uses the measured 0.73 s and 0.10→1.0 curve.

Port-vs-oracle plop check (non-clearing move, 30 fps):

| | First visible | Full size | Area at full |
| --- | ---: | ---: | ---: |
| Original | 0.60 s | 1.33 s | 2702 px |
| Port | 0.53 s | 1.27–1.33 s | 2690 px |

The remaining fan-blow/fireball timing is inferred from the same 45.6 ms engine
step; a direct oracle capture of those two specials is still desirable.

## Verified screens

* Gameplay at all three skins.
* All six top-level menus and their submenus.
* `Top Ten Highscores` (`Arcade Lines Highscores`, 632×442).
* `Arcade Lines Game Statistics` (636×451).
* `Game Over` (339×235): highest-scoring move, OK, More Statistics.
* `How to Play Arcade Lines` (510×436), five pages.
* Startup registration dialog (545×377).

## Evaluation-build limits

* The startup dialog always appears; it is dismissed with the
  `Evaluate Arcade Lines` button.
* Only the first game is playable.  `Game > New Game` immediately reaches a
  real `Game Over` dialog.  Restart the process for another scenario.
* Registration submit UI lives in `TRegistrationForm__OnSubmitClick` (`0x00505730`);
  integer setting/trial queries go through `TFivepGame__GetIntSetting`
  (`0x00430504`) and `TSettings__GetIntValue` (`0x004aecc0`).
* `About Arcade Lines` did not open in the evaluation build.

## Ghidra symbol database and reconciliation

The initial recon applied 35 names in an ephemeral session.  All verified
symbols are now persisted in [symbols.json](symbols.json) (**111** functions
and **14** vtable labels) and applied by
[`tools/ApplyArcadeLinesSymbols.java`](../../tools/ApplyArcadeLinesSymbols.java)
to the Ghidra 12.1.4 project at `/home/archvm/workspace/arcadelines.gpr` +
`/home/archvm/workspace/arcadelines.rep` (image base `0x00400000`, from
`Arcade Lines.original.exe`).  See [README.md](README.md) for the complete
111-function and 14-vtable catalogue.

Note on REA snapshots: REA 6.8.0 cannot emit an annotated `.snapshot` on
`close_binary` because `annotate_native_function` invalidates immutable
`.snapshot` export (`evidence_integrity_mismatch`), and `0x00417fa4` falls
through to `0x00417fb0` in `TAbstractJoker` vtable `+0x44`.  The persisted
Ghidra project `/home/archvm/workspace/arcadelines.rep` holds all 111 functions
and 14 vtable labels.

Key corrections and additions relative to the earlier 35-function interim table:

| Address | Name | Notes |
| --- | --- | --- |
| `0x00419f90` | `TPropellerJoker__ProcessAction` | Formerly mislabelled `TPropellerJoker__Dissolve`; lives at vtable `+0x50` (not `+0x48` `TBall__DissolveNoop` `0x0041bef0`) |
| `0x004a3b24` | `TFivepGame__ProcessPropellers` | Per-turn board scan calling `+0x50`, yielding per slide |
| `0x0049d948` | `TFivepGame__StepTurnState` | Turn state machine states `0..8`; invokes `0x004a3b24` in states `6` & `7` |
| `0x004a2a7c` | `TFivepGame__ResolveDissolveAndScore` | Formerly mislabelled `TFivepGame__ShowScore`; dissolves rows, plays `explode.ogg` OR `plop_away.ogg`, `combo.ogg`, `600`pt `TPersonalLetter`, `(delta/combo)x<combo>` popup |
| `0x004a1238` | `TFivepGame__OnTimerTick` | 1 Hz tick: `timeout.ogg` while `timeLeft < 11`, idle random colored ball `particle` glint at `rand() % 3 == 0` |
| `0x00425234` | `TAbstractBoardField__NextAxis` | Formerly mislabelled `TBoard__ResetDirection`; steps `0 -> 4 -> 1 -> 5 -> -1` |
| `0x00425254` | `TAbstractBoardField__NextDirection` | Formerly mislabelled `TBoard__NextDirection` at `0x00425234`; steps `0..3` |
| `0x0041b440` | `TBall__GetMaxInstancesOnBoard` | Returns `10000` (vtable `+0x54`) |
| `0x004df624` | `TPropellerJoker__GetMaxInstancesOnBoard` | Returns `2` (vtable `+0x54`) |
| `0x00519680` | `TAbstractBoard__CountMatchingInstances` | Counts board balls matching template class name for spawn cap |
| `0x004eafc8` | `TFivepStatistics__PopulateStatisticsForm` | Formats combo chart X labels as `"<n> x"` (`0x0069f4d5`) |

## Definitive implementation order

1. **HUD correctness (done)**
   - Score: plain decimal, blue fill + white outline, centred on `scorey`.
   - Preview: the factory queue length, first ball centred on `previewy`.
   - Sound/music sprites are clickable hotspots; toggling applies and saves.
2. **Menu parity (done)**
   - `Game Mode`, `Style/Blue Star`, `Music`, `Special FX`, `More Games`.
   - Exact Game/Graphics/Sound/Help captions, order, separators and checks.
3. **Animation fidelity (core done)**
   - Normal clears: ball shrink + additive `glitzern2` sparkle.
   - Score popup at the destination; fireball frames reserved for dynamite.
   - Move speed matched to ≈0.10 s/cell.
   - Spawn/plop matched to 0.73 s, scale 0.10→1.00.
   - Fan-blown balls slide to the line end; engine step ≈45.6 ms.
   - Still to capture: a direct fan-blow and fireball sequence.
4. **Small/medium rendering (done for static HUD)**
   - Per-set `.als` sprite rectangles are native sizes; do not scale again.
   - Set2 button region is now pixel-identical; remaining background diff is
     the resampling kernel (~0.4 levels).
5. **Window behaviour (done)**
   - The port now maximises to the usable display and centres the logical
     frame at integer scale, matching the original.  The original's client
     offset is y=177 because it also has OS title and menu bars; the port's
     client offset is y=155.
6. **Regression harness (in progress)**
   - `--screenshot` matrix for skins/screens still needs wiring.
   - `tools/oracle/compare.py` and `record_score.py` cover capture/compare.

## Open questions

* In-game menu bar: the original keeps its native menu visible during play; the
  port only shows the menu bar on the main-menu screen.  Decide whether to add
  an in-game menu bar, an F10 overlay, or document the difference.
* Registration/trial unlock so multiple games and modes can be tested in one
  process.
* Exact fan-blow slide curve and fireball duration (spawn/plop is measured).
* Crowded-board queue growth beyond 9; the port models leftovers + refill.
* Time-mode HUD (time caption, bewell) and undo-count rendering.
* Whether the original's `Style` menu ever has more than `Blue Star`.

## Oracle harness: level cache and special-piece staging

The 2026-11-15 session tried to record a live propeller slide and dynamite
explosion.  The capture itself is sound (`tools/oracle/record_move.py` records
30 fps XWD frames), but staging a special on demand exposed several behaviours
that the harness must account for.

### Levels are cached in the registry

`HKCU\Software\lazyware\al` stores the level container and the current game.
Editing `fpl/reslevN.fpl` has **no effect** until that key is deleted; the game
then rebuilds the container from the `.fpl`/`.fpt` files on the next start.
Deleting the key also resets the first-run state, so the "How to Play" window
appears and must be closed before the board is usable.

### The auto-start board is not the real game

On launch the game shows a small demo/tutorial board (five balls, no score).
`Game > New Game` is the only reliable way to start the patched level.  The
keyboard accelerator (`Alt+G`, `Return`) did not start a new game while a modal
dialog was open; clicking the menu with the mouse did.  The harness should
always use the mouse path and verify that no `Game Over` window exists.

### Which fields apply

`i_startballs` and `i_minimumrowsize` are applied.  A level patched to
`startballs=30` produced 25–28 balls; `minimumrowsize=2` produced the expected
short rows.  The factory probability fields (`i_propellerprob`,
`i_dynamiteprob`, …) did **not** produce a special-heavy board even at 100:
the boards still had only the usual one or two propellers.  Patching the
constructor defaults in the unpacked executable had no effect either, so the
factory used by the built-in modes is not the one rebuilt from the XML fields.
Special pieces therefore have to be staged through normal play (the preview
queue) or by patching the factory itself.

### Focus and modal dialogs

The original scans the board when the window regains focus or resumes.  A line
that is already present is consumed **instantly** on focus, without animation.
A capture must keep the game focused from before the move until after the
burst, and must release any mouse button left down by an interrupted drag.

`Game Over` is a modal window at `(630,482)` size `339x235`; its button is at
`(798,698)`.  It leads to the `Well Done!` high-score dialog, which needs a name
typed and `Return`.  The `Arcade Lines Highscores` window then needs
`Escape`/`Return` to return to the game.  A modal dialog silently swallows the
drag events, which looks like a broken capture.

### Propeller idle sprite

The demo board with a block of propellers shows a **static** propeller sprite
(`propeller2` for the whole 3 s capture).  The 5-frame `set3_propeller_active`
loop is only played by an active in-game propeller, so it cannot be measured
from that board.

**Next step:** stage a special through the preview queue.  `capture.py` already
locates the preview bands; the first preview ball can be matched against the
atlas.  Place a preview propeller into a 4-of-5 line and record the burst, or
place a preview dynamite into a 5-line.  A normal `minimumrowsize=5` board keeps
the game stable while the move is prepared.
