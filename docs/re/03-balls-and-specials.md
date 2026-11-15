# 03 — Balls and special pieces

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
| `TAbstractBoard::SetStatusForCertainBallColor` (`0x005181d8`) | dynamite loop in `Game::searchAndDissolveRows` |
| `TPaintBucketJoker::SetState` (`0x0041979c`) | `Game::paintBucketSetState` |
| `TPaintBucketJoker::Dissolve` (`0x004188f0`) | `Game::searchAndDissolveRows` (bucket chain) |
| `TPropellerJoker::Dissolve` (`0x00419f90`) | `Game::propellerDissolve` |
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
changes only its first colour (the original writes `+0x1e8` and leaves
`+0x1f0` untouched).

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
2. `TDynamiteJoker::Dissolve` (`0x00419720`) calls
   `TAbstractBoard::SetStatusForCertainBallColor` (`0x005181d8`) with that
   colour and state `6`. The function walks the whole board and calls
   `TColoredBall::SetState(6)` on every ball whose first or second colour
   equals the colour. State `6` is the fireball state.
3. The marked balls are removed by the board update and play the 14-frame
   explosion. This includes the **balls of the row itself**: the four red row
   balls in a red row with dynamite are marked and explode instead of using
   the normal shrink dissolve.
4. The exploded balls do **not** score. Only the original row scores.

Two-colour balls containing the colour are removed too. Jokers and other
specials are not removed unless they were in the original row.

The port collects the marked cells before removing the structure, explodes
the structure cells that match, and shrinks only the dynamite itself.

## Paint bucket

`TPaintBucketJoker` (`vtable 0x00698084`). A wildcard. When it dissolves:

1. `TFivepLevel::RandomBallColor` (`0x004e8268`) returns
   `random() % (regularColors - 1)`. The last regular colour is excluded.
2. `TPaintBucketJoker::SetState` (`0x0041979c`) repaints every coloured ball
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

`TPropellerJoker` (`vtable 0x00697df4`). A wildcard. The effect is
`TPropellerJoker__Dissolve` (`0x00419f90`):

```text
for direction in N, S, NE, SW, E, W, SE, NW:
    find the first non-empty cell in that direction
    if none: continue
    continue past that ball through empty cells
    remember the farthest empty cell
    if there is no empty cell beyond the ball: continue
    move the ball to that farthest empty cell
    dissolve the fan
    play fan.ogg
    return
```

So a fan blows one ball outward, in the first direction that has room. The
ball slides to the end of the empty run. The fan itself is consumed.

**Ordering matters:** `TAbstractBoard__SearchAndDissolveRow` calls every
ball's `+0x48` (the special dissolve) **before** it removes the structure.
The fan therefore sees its own row still on the board. If the nearest ball in
the chosen direction is part of that row, it is blown first and the row is
removed afterwards. The port now fires the fan before clearing the structure;
the earlier order cleared the row first, so the fan usually had nothing left
to blow.

The port scans the same eight board directions (N, S, NE, SW, E, W, SE, NW) —
the four lines through the fan, each checked in both directions — and stops
after the first successful blow.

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

| Ball | `+0x48` |
| --- | --- |
| regular / two-colour / joker / multiplicator / fan / magnet | no-op (`0x0041bef0`) |
| paint bucket | `0x004188f0` |
| dynamite | `0x00419720` |
| hourglass | `0x00419e44` |

The fan's effect lives at slot `+0x50` (`0x00419f90`). The dissolve loop only
calls `+0x48`, so the fan is triggered by its own animation/blitter path rather
than by the generic loop. The port triggers it when the fan is dissolved,
which reproduces the visible behaviour.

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

- The bucket's two-colour repaint changes only the first colour, matching the
  binary. When the new first colour equals the second colour the ball is still
  drawn with its fixed two-colour sprite, as in the original.
- The magnet is intentionally absent.
