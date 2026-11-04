# 04 — Scoring, combos, and time bonuses

## Base points for one row

`TFivepStatistics::UpdateScore` (`0x004eab54`) computes a row's base points
from its length. Let `n` be the number of balls in the row. Diagonal rows are
treated as one ball longer:

```text
size = n + (diagonal ? 1 : 0)
points = 3
for i = 2; i < size - 3; ++i:
    points += i
```

The loop is `for (i = 2; i < size - 3; ++i)`, which is the same as
`3 + 2 + 3 + … + (size - 4)`.

| Row length | Diagonal? | Size | Base points |
| ---: | :---: | ---: | ---: |
| 5 | no | 5 | 3 |
| 5 | yes | 6 | 5 |
| 6 | no | 6 | 5 |
| 6 | yes | 7 | 8 |
| 7 | no | 7 | 8 |
| 7 | yes | 8 | 12 |
| 8 | no | 8 | 12 |
| 8 | yes | 9 | 17 |
| 9 | no | 9 | 17 |
| 9 | yes | 10 | 23 |
| 10 | no | 10 | 23 |
| 11 | no | 11 | 30 |
| 12 | no | 12 | 38 |
| 13 | no | 13 | 47 |
| 14 | no | 14 | 57 |
| 15 | no | 15 | 68 |
| 16 | no | 16 | 80 |

The port's `Game::baseScore` encodes exactly this table and extends it by 13
points per extra ball.

## Row multiplier

`TDissolvedStructure::GetMaxMultiplier` (`0x004c1c44`) returns the maximum
`+0x40` value over the row's balls:

- regular, two-colour, joker, dynamite, bucket, fan, hourglass: 1;
- multiplicator: 3, 6, or 9.

The row contributes `basePoints * maxMultiplier`. Two multipliers in one row
therefore count only the higher one; the lower one is an ordinary wildcard.

## Combo streak

The combo counter lives at `TFivepStatistics + 0x1e4`.

- `TFivepStatistics__AddDissolvedStructure` (`0x004c2664`) increments it once
  per dissolved structure.
- `TFivepStatistics__EndMove` (`0x004c0340`) resets it when a move produces no
  row, and records the combo statistic.
- The counter persists across consecutive clearing moves, so a streak of
  clearing moves grows the multiplier: 1x, 2x, 3x, …
- A move that dissolves several rows increments the counter several times.

`UpdateScore` sums every structure's `basePoints * maxMultiplier`, then
multiplies the **whole move** by the final combo counter:

```text
moveScore = comboCounter * Σ (basePoints(row) * maxMultiplier(row))
score += moveScore
```

This is why the same two rows can be worth more later in a streak. The port
reproduces this: `resolveMatches` accumulates `sumBase`, then adds
`combo_ * sumBase` once at the end of the move.

## Time-mode bonuses

When the level is time-based, `UpdateScore` adds two bonuses after the score.

### Row bonus

A 10-entry table indexed by the **total number of balls dissolved in the
move**, capped at 9:

| Total balls | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9+ |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Seconds | 0 | 0 | 0 | 0 | 0 | 0 | 4 | 9 | 15 | 25 |

This is a per-move bonus, not a per-row bonus.

### Combo bonus

An 8-entry table indexed by the combo counter, capped at 7:

| Combo | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7+ |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Seconds | 0 | 0 | 4 | 9 | 15 | 25 | 35 | 50 |

The bonus is only added when the combo is greater than 1.

### Hourglass

Each hourglass in a dissolved row adds a flat 15 seconds. This is separate
from the two tables and happens during the dissolve, before `UpdateScore`.

## What does not score

- Balls removed by a dynamite explosion do not score. Only the row that
  contained the dynamite scores.
- Balls removed by a fan are moved, not dissolved, so they do not score
  directly. If the move creates a new row, that row scores in the cascade.
- The fan itself scores as part of its row.

## Cascades

A paint bucket repaint or a fan push can create a new row in the same move.
The original calls `SearchAndDissolveRow` again for each affected ball. The
port loops:

```text
matches = findMatches()
while matches not empty:
    add each row to the score and combo
    remove the rows
    apply dynamite / bucket / fan / hourglass
    matches = findMatches()
```

Every cascade row increments the combo counter and contributes its base
points. The final move multiplier is the counter after the last cascade.

## Overlapping rows

A cross (a horizontal and a vertical row sharing a cell) produces two
structures. The shared cell is removed by the first structure; the second
structure still scores its full base points because the original builds the
structures before removing anything. The port computes all structures first,
then removes them, so the same rule holds.

## Verification

The headless self-test exercises every mode with thousands of random moves and
checks that scores, undo counts, and timers stay non-negative. A future golden
test should pin specific boards and compare the exact score and time bonus
against the formulas above.
