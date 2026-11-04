# 05 — Spawning, probabilities, and the schedule

## Weighted table

`TFivepLevel__InitializeBallFactory` (`0x004e77c4`) builds the table. The
weights are not the raw `.fpl` values; each probability is multiplied by 10.

Let `n = regballcolors`.

| Entry | Weight | Count |
| --- | ---: | ---: |
| regular colour `c` | `2000 / n` (integer division) | `n` |
| simple joker | `jokerprob * 10` | 1 |
| blue/white | `twocolorprob * 10` | 1 |
| red/orange | `twocolorprob * 10` | 1 |
| green/yellow | `twocolorprob * 10` | 1 |
| multiplicator 3x | `(multiplicatorprob * 10) / 3` | 1 |
| multiplicator 6x | `(multiplicatorprob * 10) / 3` | 1 |
| multiplicator 9x | `(multiplicatorprob * 10) / 3` | 1 |
| paint bucket | `bucketprob * 10` | 1 |
| dynamite | `dynamiteprob * 10` | 1 |
| propeller | `propellerprob * 10` | 1 |
| hourglass | `hourglassprob * 10` | 1 |

Notes:

- The regular weights total 2000 (minus the remainder of the division).
- The three two-colour variants each get the full `twocolorprob * 10`, so the
  two-colour category is three times that weight.
- The three multiplicator variants split `multiplicatorprob * 10` evenly.
- The magnet is never added.
- The hourglass is added even in non-time modes, but `hourglassprob` is 0
  there, so it cannot spawn.

For the Regular level (`n=7`, joker=7, two-colour=4, bucket=2, dynamite=2,
mult=2, fan=1):

```text
regular: 7 × 285 = 1995
joker:   70
two-col: 3 × 40 = 120
mult:    3 × 6  = 18
bucket:  20
dynamite:20
fan:     10
hourglass:0
total:   2253
```

## Selection

`TBallFactory__CreateNewBall` (`0x004be7c0`) draws a uniform integer in
`[1, total]` and walks the table, subtracting each weight until the remainder
is ≤ 0. The port uses the same walk with `std::mt19937`.

The original RNG is `FUN_0042f8d0`. It is a Borland/Delphi-style generator,
not `std::mt19937`, so the exact sequence is not reproduced. The distribution
is reproduced exactly; the sequence is not. This is acceptable for gameplay
but means a recorded original game cannot be replayed move-for-move.

## Initial board

`TFivepGame__StartNewGame` (`0x0049f788`) resets the statistics and the spawn
schedule. The board is filled with `startballs` pieces taken from the preview
buffer, not from a separate generator:

```text
setStartNextBalls(): fill NUMBER_OF_BALLS_ON_START preview entries
setBallsOnBoard(true): drop those entries on random empty cells
setNextBalls(): refill the preview
```

The port's `placeStartBalls` does the same: it consumes the front of the
preview queue and refills it.

## Placement

`setBallsOnBoard` uses rejection sampling:

```text
randomIndex = 0
do:
    if randomIndex > 2:
        scan from the last random cell for the first empty cell
        if found: use it and stop
        randomIndex = 0
    x = random(0..8)
    y = random(0..8)
    randomIndex++
while cell is occupied
```

The first three attempts are uniform. After three collisions the game scans
the board from the last random position and takes the first empty cell. The
port implements this, including the scan start position.

## Preview queue

The preview buffer holds up to 9 balls (`MAX_NEXTBALLS`). The UI shows the
first 7 (`MAX_NEXTBALLS_SHOWN`); the remaining two are hidden but still count.
When a ball is placed, it is removed from the front and a new one is generated
at the back.

The “Next Balls” count in the HUD is `nextnewballs`, not the preview length.

## Balls-per-move schedule

`TFivepLevel__ResetSpawnSchedule` (`0x004e4200`) initialises:

```text
stepsBallInc      = startsteps
nextStepsBallInc  = startnextsteps
currentNewBalls   = startnewballspermove
nextNewBalls      = startnewballspermove
undo              = startundo
time              = starttimeleft
```

`TFivepLevel__AdvanceSpawnSchedule` (`0x004e4188`) runs after a non-clearing
move:

```text
if increasenmoves == 0: return

if stepsBallInc == 0:
    stepsBallInc = stepsBallInc + nextStepsBallInc
    nextNewBalls = currentNewBalls + 1
    nextStepsBallInc -= 1
    if stepsBallInc == 0:
        nextStepsBallInc = increasenmoves
        stepsBallInc = increasenmoves
        currentNewBalls += 1
else:
    stepsBallInc -= 1
    nextNewBalls = currentNewBalls
```

The effect is a staircase: every `increasenmoves` moves the number of balls
per move rises by one, with a short intermediate step. The port implements
this in `Game::advanceSchedule`.

A clearing move does **not** advance the schedule and does **not** drop new
balls. If a clear empties the board, the original refills it from the preview;
the port does the same.

## Mode mapping

The eight shipped levels are:

| Handle | Name |
| ---: | --- |
| 0 | Kids |
| 1 | Easy |
| 2 | Regular |
| 3 | Difficult |
| 4 | Pro |
| 5 | Regular Light Edition |
| 6 | Custom |
| 7 | Time Based |

The handle is stored at `TFivepLevel + 0x170` and is used by the level
container to pick the file. The names above match the menu captions in the
English resources.
