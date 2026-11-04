# 03 — Balls and special pieces

## Matching model

A row is a maximal run of at least `minimumrowsize` (normally 5) mutually
compatible balls along one of four axes:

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

A two-colour ball narrows the candidate colours to its pair. A regular ball
narrows them to one colour. A wildcard does not narrow them. If the candidate
set becomes empty, the run ends and a new run starts at the offending ball.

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
2. `TAbstractBoard::ExplodeColor` (`0x005181d8`) walks the whole board and
   removes every ball whose first or second colour equals that colour.
3. The exploded balls do **not** score. Only the original row scores.

Two-colour balls containing the colour are removed too. Jokers and other
specials are not removed unless they were in the original row.

The port plays `explode.ogg` and spawns an explosion animation on every
removed ball.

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
ball slides to the end of the empty run. The fan itself is consumed. The port
implements exactly this order and stops after the first successful blow.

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

## What the port still approximates

- The fan's exact trigger point inside the animation is not fully traced.
- The bucket's two-colour repaint changes only the first colour, matching the
  binary, but the visual result for a two-colour ball whose first colour
  becomes equal to its second is not separately handled.
- The magnet is intentionally absent.
