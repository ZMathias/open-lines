# 05 - Spawning, probabilities, and the schedule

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
`[1, total]` and walks the weighted table, subtracting each weight until the
remainder is ≤ 0. It wraps that roll in a `do ... while` rejection loop:

```text
do {
    pick candidate template by weighted LCG roll
    trialAllowed = levelCheck(candidate)
    currentCountOnBoard = TAbstractBoard__CountMatchingInstances(board, candidate)
    maxOnBoard = candidate->vtable[+0x54]()   // GetMaxInstancesOnBoard
} while (maxOnBoard <= currentCountOnBoard || !trialAllowed)
```

`TAbstractBoard__CountMatchingInstances` (`0x00519680`) counts balls on the
board whose class name matches the chosen template. Template vtable `+0x54`
(`TBall__GetMaxInstancesOnBoard` `0x0041b440`) returns `10000` for every piece
except `TPropellerJoker__GetMaxInstancesOnBoard` (`0x004df624`), which returns
**`2`** - capping propellers on the board at 2.

The original RNG is `FUN_0042f8d0`, a thunk to `FUN_0060d7e4`, the compiler
runtime's 32-bit LCG:

```text
state = state * 0x015A4E35 + 1      (mod 2^32)
rand() = (state >> 16) & 0x7FFF
```

`srand` (`FUN_0060d7b8`) stores the seed and advances once, so the first
`rand()` after `srand(s)` uses `s * 0x015A4E35 + 1`. Rather than replicating the
32-bit LCG and plain `%` modulo bias, the port uses a 64-bit `xoshiro256**`
generator (`GameRng` in `src/game.h`) seeded via SplitMix64 with rejection-sampled
unbiased bounded draws (`GameRng::bounded`), eliminating the ~7.1% Regular early-color
modulo skew while keeping startup seeding and fixed `--seed` determinism.

Bounded draws are plain modulo, as in the original:

- ball type: `rand() % total + 1`
- empty cell: `rand() % emptyCount`
- bucket colour: `rand() % (regularColors - 1)`

## Initial board

`TFivepGame__StartNewGame` (`0x0049f788`) does:

```text
ResetSpawnSchedule()
ClearFactory()
GenerateBalls(startballs)     // 0x49fb4e
InjectBalls()                 // 0x49fbbd: all startballs land
GenerateBalls(nextNewBalls)   // 0x49fcbe: initial preview queue
```

The start balls are generated directly, not taken from the preview.  They are
placed uniformly on empty cells and play the normal plop.  The port's
`placeStartBalls` now does this, then fills the preview with exactly
`nextNewBalls` pieces.

## Placement

`BoardGetRandomFreeField` (`0x4e3a34`) enumerates every empty cell and returns
`buf[rand() % buf.count]`.  There is **no rejection sampling**, no row/column
bias, no anti-match rule and no top-down preference.  Multiple balls injected in
one move each re-enumerate the empty cells, so earlier balls are seen as
occupied; the result is a uniformly random subset of the empty cells.

The old note about rejection sampling and a row-major scan was wrong.  The port
now uses the uniform empty-cell pick.

## Spawn timing and queue

`TFivepGame__InjectBalls` (`0x004aa360`, called from `TFivepGame__StepTurnState`
`0x0049d948` state 7 on non-clearing moves, and from `TFivepGame__SetState`
`0x004aa158` when transitioning to state 0 on a completely empty board) is:

```text
count = level->nextNewBalls
empty = board->EmptyCount()
if empty <= 8:            count -= (count > 2) ? 2 : 1
else if count > 2 && empty <= 32: count -= 1
count = min(count, 9)

InjectBalls()             // drain the queue, LIFO, stop at zero empty cells
GenerateBalls(count)      // append the refill
```

Rules:

* **Every completed move advances the schedule**, including moves that clear
  lines (`0x49e0f7` and `0x49e195`).
* **Balls are injected only on a clean move** - no structure dissolved anywhere
  in the cascade.  A clear injects and refills nothing, unless it empties the
  board completely; then the same spawn path runs.
* The number that actually lands is the **queue length built at the end of the
  previous refill**, not the freshly computed `nextNewBalls`.  The new rate
  therefore takes effect one move later.
* The queue can grow above the nominal rate when the board is crowded:
  `InjectBalls` stops at zero empty cells and leaves the leftovers queued, then
  `GenerateBalls` appends the new refill.
* Time Based mode spawns per move, not on a timer.

The port implements this with `spawnFromQueue()`, `spawnAndRefill()` and
`refillCount()` in `src/game.cpp`.

## Preview queue

The preview **is** the factory queue (`TBallFactory +0x13c`).  `DrawPreview`
(`0x4b060c`) walks it and stops at the skin's `max_preview_size` (8 in all
shipped `.als` files).  There is **no `+1` lookahead**.

Fresh-game counts:

| Mode | Initial preview |
| --- | ---: |
| Kids, Easy, Regular | 2 |
| Difficult, Pro | 4 |
| Regular Lite, Custom, Time Based | 3 |

The old note that Regular shows 3 was a mid-game capture with an accumulated
queue (or counted the "Next Balls" caption band).  The queue can exceed 9 on a
crowded board; the display still caps at 8.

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

`TFivepLevel__AdvanceSpawnSchedule` (`0x004e4188`) runs after **every**
completed move:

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

The `.fpl` fields `i_currentnewballspermove`, `i_nextmovenewballs`,
`i_stepsballinc` and `i_nextstepsballinc` are **saved mid-game state**, not
start values; the reset overwrites them.  Difficult's file has
`i_startnewballspermove = 4` and `i_currentnewballspermove = 5`; the new game
starts at 4.

| Mode | `startballs` | `startnewballs` | `increasenmoves` | `startsteps` | `startnextsteps` |
| --- | ---: | ---: | ---: | ---: | ---: |
| Kids | 3 | 2 | 0 | 0 | 0 |
| Easy | 5 | 2 | 0 | 0 | 0 |
| Regular | 5 | 2 | 25 | 10 | 10 |
| Difficult | 17 | 4 | 25 | 0 | 0 |
| Pro | 30 | 4 | 10 | 0 | 0 |
| Regular Lite | 5 | 3 | 25 | 0 | 0 |
| Custom | 10 | 3 | 10 | 0 | 0 |
| Time Based | 15 | 3 | 20 | 0 | 0 |

The port implements the recurrence in `Game::advanceSchedule` and calls it on
every completed move.

Every completed move, including a clearing move, advances the schedule
(`0x0049e0f7` and `0x0049e195`), though a clearing move does **not** drop new
balls unless the clear empties the board completely; then `TFivepGame__SetState(0)`
(`0x004aa158`) triggers `TFivepGame__InjectBalls` (`0x004aa360`). The port runs
the same schedule and empty-board refill rules.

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
