# 03 - Balls and special pieces

## Matching model

`TAbstractBoard::SearchAndDissolveRow` (`0x0051731c`) restarts at every ball and
walks both ways along one axis. `DissolveAndCollectBall` (`0x00517ed8`) keeps
every ball that fits the **anchor** ball through `FitsTogetherWith`
(`0x00417df4`, vtable `+0x44`, `allowJoker = true`). The anchor is always a
coloured ball; a joker is never an anchor, which is also why a row of only
jokers is invalid.

A row is a run of at least `minimumrowsize` (normally 5) balls along one of four
axes:

- horizontal,
- vertical,
- top-left → bottom-right diagonal,
- bottom-left → top-right diagonal.

Compatibility is implemented by `TColoredBall::FitsTogetherWith`
(`0x00417df4`):

```text
fits(a, b):
    if b is not coloured:
        return allowJoker and b.isJoker()
    if a.color == b.color: return true
    if a.secondColor == b.color: return true
    if a.color == b.secondColor: return true
    if a.secondColor == b.secondColor: return true
    return false
```

`isJoker()` is slot `+0x30` and returns 1 for every special piece, not only the
simple joker. So:

- regular balls match by colour;
- two-colour balls match either of their two colours;
- **every special is a wildcard** (joker, dynamite, bucket, multiplier, fan,
  hourglass, magnet);
- a row must contain at least one regular ball. A row of only wildcards is
  rejected because the original only records the row colour when it sees a
  base-colour ball.

A two-colour ball fits either of its pair. A regular ball fits only its colour.
Every special fits anything. Because the anchor is fixed, a joker can sit next
to an incompatible ball and still complete the coloured run on its other side:
`red / joker / yellow / yellow / yellow / yellow` dissolves the five yellow-side
balls. The earlier left-to-right scan folded the joker into the dead `red`
run and missed the line; `collectDissolvedStructures` now mirrors the anchored
search and deduplicates the identical structures reported by each anchor.

### Original → port names

| Original (address) | Port |
| --- | --- |
| `FivepClones::TDissolvedStructure` | `DissolvedStructure` |
| `TAbstractBoard::SearchAndDissolveRow` (`0x0051731c`) | `Game::searchAndDissolveRows`, `Game::collectDissolvedStructures` |
| `TAbstractBoard::DissolveAndCollectBall` (`0x00517ed8`) | anchor walk in `Game::collectDissolvedStructures` |
| `TColoredBall::FitsTogetherWith` (`0x00417df4`) | `fitsAnchor` + `Piece::matches` |
| `TDissolvedStructure::GetMostFrequentColor` (`0x004c1f60`) | `Game::getMostFrequentColor` |
| `TAbstractBoard__ExplodeColor` (`0x005181d8`) | dynamite loop in `Game::searchAndDissolveRows` |
| `TPaintBucketJoker::SetState` (`0x0041979c`) | `Game::paintBucketSetState` |
| `TPaintBucketJoker::Dissolve` (`0x004188f0`) | `Game::searchAndDissolveRows` (bucket chain) |
| `TPropellerJoker__ProcessAction` (`0x00419f90`, `+0x50`), `TFivepGame__ProcessPropellers` (`0x004a3b24`) | `Game::propellerDissolve` (port currently fires on dissolve rather than per turn) |
| `TFivepLevel::RandomBallColor` (`0x004e8268`) | `Game::randomBallColor` |

## Regular ball

`TSimpleColoredBall` (`vtable 0x00698310`). One colour, index 0…8. Movable,
scores normally.

## Two-colour ball

`TTwoColorBall` (`vtable 0x00698268`). Two colours:

| Pair | First | Second |
| --- | ---: | ---: |
| blue/white | 1 | 3 |
| red/orange | 2 | 6 |
| green/yellow | 5 | 4 |

It fits a row of either colour. It scores as one normal ball. The paint bucket
(`TPaintBucketJoker__RepaintNeighbors` `0x0041979c`) writes only its first
colour (`+0x1e8`) and leaves `+0x1f0` (`secondcolor`) untouched, then calls
`0x004bdc14(ball + 0x134)` → `0x004140a0` →
`TFivepBlitAnimatorFactory__CreateSimpleColoredBallBlitter` (`0x004c4180`) to
queue a replacement blitter via `0x00452f84` / `0x00489bc0` (swapped in by
`TBlitQueue::Step` `0x0048a45c`). Because `CreateSimpleColoredBallBlitter` only
selects a `twocolor*` sprite for the three canonical pairs `(1,3)`, `(2,6)`,
and `(5,4)` and falls back to the solid `color1` sprite (`blue`, `red`,
`green`, etc.) for any other pair, the original binary renders a repainted
non-canonical two-colour ball as a solid `newColor` ball even though
`TColoredBall::FitsTogetherWith` (`0x00417df4`),
`TDissolvedStructure::GetMostFrequentColor` (`0x004c1f60`), and
`TAbstractBoard::ExplodeColor` (`0x005181d8`) still read `+0x1f0`. The port
keeps the exact `+0x1e8` mutation and matching rules, but `BoardRenderer`
composites a 4-quadrant ball from both active colours (`color` in TL/BR,
`color2` in TR/BL) whenever `(color, color2)` is distinct and non-canonical, and
draws `regular[color]` when `color == color2`.

## Simple joker

`TSimpleJoker` (`vtable 0x006981c4`). A wildcard with no colour. It fits any
row, but a row made only of jokers is not valid. It scores as one normal ball.

## Multiplicator joker

`TMultiplicatorJoker` (`vtable 0x00697f3c`). Three variants: 3x, 6x, 9x. It is
a wildcard and scores as one normal ball, but it also multiplies the row's
base points by its value.

`TDissolvedStructure::GetMaxMultiplier` (`0x004c1c44`) returns the maximum
`+0x40` value over the row's balls. Normal balls return 1; multiplicators
return 3, 6, or 9. Therefore:

- two multipliers in one row are pointless: only the higher one counts;
- the lower one behaves like an ordinary joker for matching;
- the multiplier applies to the row's base points, before the combo streak
  multiplier is applied to the whole move.

## Dynamite bar

`TDynamiteBarJoker` (`vtable 0x00697fe0`). A wildcard. When it dissolves:

1. `TDissolvedStructure::GetMostFrequentColor` (`0x004c1f60`) counts both
   colours of every coloured ball in the dissolved row and returns the most
   frequent colour (first maximum).
2. `TDynamiteBarJoker__Dissolve` (`0x00419720`) calls
   `TAbstractBoard__ExplodeColor` (`0x005181d8`) with that
   colour and state `6`. The function walks the whole board and calls
   `TColoredBall::SetState(6)` on every ball whose first or second colour
   equals the colour. State `6` is the fireball state.
3. `TAbstractBoard__SearchAndDissolveRow` (`0x0051731c` @ `0x00517a31`) sets the
   dissolved row balls to shrink-dissolve state `2` **before** calling `+0x48`
   (`TDynamiteBarJoker__Dissolve`).  Inside `TAbstractBoard__ExplodeColor`
   (`0x005181d8` @ `0x005182c5`), only balls in idle state `0` are promoted to
   state `6` (fireball explosion).  Therefore the **row balls shrink-dissolve**,
   while every other matching regular or two-colour ball on the board explodes
   with the 14-frame explosion!
4. The exploded balls do **not** score. Only the original row scores.

Two-colour balls containing the colour are removed too. Jokers and other
specials are not removed unless they were in the original row.

The port removes and shrink-dissolves the row cells first, then explodes all
remaining regular and matching two-colour balls on the board.

## Paint bucket

`TPaintBucketJoker` (`vtable 0x00698084`). A wildcard. When it dissolves:

1. `TFivepLevel::RandomBallColor` (`0x004e8268`) returns
   `random() % (regularColors - 1)`. The last regular colour is excluded.
2. `TPaintBucketJoker__RepaintNeighbors` (`0x0041979c`) repaints every coloured ball
   within **Chebyshev distance 2** of the bucket. The initial recursion depth
   is 1; the function repaints the neighbours and recurses once more, so the
   covered area is the full 5×5 square around the bucket.
3. Only coloured balls are repainted. Jokers, dynamite, multipliers, fans and
   hourglasses keep their identity.
4. `TPaintBucketJoker::Dissolve` (`0x004188f0`) then calls
   `SearchAndDissolveRow` for every repainted ball, so newly created rows
   dissolve in the same move and count toward the combo.
5. `splash.ogg` plays.

The repaint is the reason a bucket can create a chain reaction: repaint a
cluster, complete a row, dissolve it, and the next scan may complete another.

## Propeller / fan

`TPropellerJoker` (`vtable 0x00697df4`). A wildcard, immovable
(`TPropellerJoker__IsMovable` `0x004df61c`, vtable `+0x24`, returns `0`), and
capped at **2 instances on the board** (`TPropellerJoker__GetMaxInstancesOnBoard`
`0x004df624`, vtable `+0x54`).

Crucially, `TPropellerJoker`'s `+0x48` (`Dissolve`) slot is `TBall__DissolveNoop`
(`0x0041bef0`): **dissolving a fan as part of a 5-ball line has no blow effect**.
Instead, its active effect lives at **vtable `+0x50`**:
`TPropellerJoker__ProcessAction` (`0x00419f90`) using `TAbstractBoardField__NextAxis`
and `fan.ogg`.

`TFivepGame__StepTurnState` (`0x0049d948`) calls `TFivepGame__ProcessPropellers`
(`0x004a3b24`) **on every turn** in **states 6 (post-spawn) and 7 (post-move)**:

```text
TFivepGame__ProcessPropellers():
    iterate board cells via TAbstractBoard__GetNextBallHandle (0x00518464)
    call ball->vtable[+0x50]()
    if it returned 1 (a ball was blown):
        yield (return 1) so the slide animation completes before resuming
    when all cells return 0:
        states 6 & 7 loop over moved/affected handles and call
        TFivepGame__ResolveDissolveAndScore (0x004a2a7c) to clear any new lines
```

Inside `TPropellerJoker__ProcessAction` (`0x00419f90`):

```text
dir = TAbstractBoardField__NextDirection(-1)   // 0 (North)
while dir != -1:
    check dir, then (dir + 4) & 7:
        find the first non-empty cell in that direction
        if found, continue past that ball through empty cells to the farthest empty cell
        if there is at least one empty cell beyond the ball:
            TBall__BlowToField(ball, farthestEmpty)   // TMovingMotor "pushmotor"
            set propeller state to 7 (consumed/dissolving via 0x004118f8)
            play fan.ogg
            return 1
    dir = TAbstractBoardField__NextAxis(dir)   // 0 -> 4 -> 1 -> 5 -> -1
return 0
```

Because `TAbstractBoardField_TSquareState__NextAxis` (`0x00425ff4`) steps `-1 -> 0 -> 4 -> 1 -> 5 -> -1`
and board wiring (`0x004bd5dc`) assigns `0=N, 4=S, 1=W, 5=E` (with diagonals at
`2=NW, 3=SW, 6=SE, 7=NE`), `TPropellerJoker__ProcessAction` only checks
orthogonal directions (`N/S` then `W/E`) and never visits diagonals.

When a fan blows a ball, it slides to the end of the empty run, the fan itself
is consumed (state `7`), and any 5-ball line created by the slide is immediately
scored and dissolved when `ProcessPropellers` finishes (`0x0049d948` states 6 & 7).

The port models this per-turn `ProcessPropellers` / orthogonal `NextAxis` loop in
`src/game.cpp` (`PostMovePropellers` and `PostSpawnPropellers`).

## Hourglass

`THourGlassJoker` (`vtable 0x00697d50`). A wildcard. `THourGlassJoker__Dissolve`
(`0x00419e44`) adds **15 seconds** to `currenttimeleft` and plays
`hourglass.ogg`. Multiple hourglasses in one row each add 15 seconds. It is
only spawned in time mode because `hourglassprob` is 0 in the other levels.

## Magnet

`TMagnetJoker` (`vtable 0x00697e98`) exists, has a blitter, and has a vtable
entry, but `TFivepLevel::InitializeBallFactory` never adds it to the weighted
table. There is no `i_magnetprob` field in the shipped `.fpl` files. It is
dead content in 1.81 and the port does not spawn it.

## Special-effect dispatch

The row dissolver calls slot `+0x48` on every ball in the dissolved structure.
The implementations are:

| Ball | `+0x48` (`Dissolve`) | `+0x50` (`ProcessAction`) |
| --- | --- | --- |
| regular / two-colour / joker / multiplicator | `TBall__DissolveNoop` (`0x0041bef0`) | `TBall__ProcessActionNoop` (`0x0041bf00`) |
| paint bucket | `TPaintBucketJoker__Dissolve` (`0x004188f0`) | `TBall__ProcessActionNoop` (`0x0041bf00`) |
| dynamite | `TDynamiteBarJoker__Dissolve` (`0x00419720`) | `TBall__ProcessActionNoop` (`0x0041bf00`) |
| hourglass | `THourGlassJoker__Dissolve` (`0x00419e44`) | `TBall__ProcessActionNoop` (`0x0041bf00`) |
| propeller / fan | `TBall__DissolveNoop` (`0x0041bef0`) | `TPropellerJoker__ProcessAction` (`0x00419f90`) |
| magnet | `TBall__DissolveNoop` (`0x0041bef0`) | `TMagnetJoker__ProcessAction` (`0x00419e3c`, returns 0) |

The row dissolver (`0x0051731c`) only calls `+0x48`; the fan's `+0x50` action is
dispatched separately on every turn by `TFivepGame__ProcessPropellers`
(`0x004a3b24`) inside `TFivepGame__StepTurnState` (`0x0049d948`) states 6 and 7.

## Animations (`.als` + binary)

| Situation | Resource | Timing |
| --- | --- | --- |
| Ball appears | `set3_<name>_plopping_up.jpg` | 16 steps, scale 100→1000, measured 0.73 s |
| Propeller on the board | `set3_propeller_active.jpg` | 5-frame loop, same 45.6 ms/step |
| Any ball dissolves | ball sprite shrink only | ball gone after 22 frames at 30 fps (0.73 s) |
| Score gained | native-size blue/white font digit + `set3_sfx0part1/2` (`bluestar_set3_glitzern2.tga`, additive) at the digit's lower-right | digit stays over the destination ball; sparkle 12 + 12 steps (≈1.09 s) |
| Dynamite removes a colour | `set3_explosion.jpg` | 14 frames × 45.6 ms ≈ 0.64 s, one instance per removed ball |
| Propeller pushes a ball | `TMovingMotor` (`pushmotor`) | same 0.10 s/cell constant-speed ramp as a ball move |
| Bucket splash / hourglass | normal dissolve sparkle | `splash.ogg` / `hourglass.ogg` |

The explosion frames are 80×80 cells in `bluestar_set3_balls.tga`
(`set3_explosion0..13`) and are drawn over the removed cell. The port keeps the
frames on the ball atlas and composites them additively, matching the additive
sparkle path; the frame index is `t / 0.64 * 14`.

## What the port still approximates

- For repainted two-colour balls (`TPaintBucketJoker__RepaintNeighbors` `0x0041979c`
  mutates `+0x1e8` while leaving `+0x1f0` untouched), the original's
  `CreateSimpleColoredBallBlitter` (`0x004c4180`) falls back to the solid
  `regular[color1]` sprite whenever `(color1, color2)` is not one of the three
  canonical pairs `(1,3)`, `(2,6)`, `(5,4)`, hiding the still-active second
  colour. The port intentionally improves visual honesty by compositing a
  4-quadrant two-colour sprite from `regular[color]` and `regular[color2]` for
  non-canonical distinct pairs (and drawing `regular[color]` when
  `color == color2`), while keeping matching, dynamite, and save/load logic
  identical to the original.
- The magnet is intentionally absent.
