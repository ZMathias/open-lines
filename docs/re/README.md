# Arcade Lines 1.81 — Reverse-Engineering Notebook

This directory is the open-source companion to the port. It records what the
original Windows binary actually does, with addresses, class names, and the
reasoning behind each behaviour that the port reproduces.

The goal is not to ship the original game. It is to make the reimplementation
auditable: every non-obvious rule in `src/game.cpp` should have a matching note
here, and every note should point at a named function or vtable in the Ghidra
database.

## Target

| Item | Value |
| --- | --- |
| Executable | `Arcade Lines.exe` |
| Version | 1.81 |
| Compiler | Borland C++ Builder 4 (`x86:LE:32:default`, `borlandcpp`) |
| Image base | `0x00400000` |
| Ghidra project | `arcadelines` / `Arcade Lines.exe` |
| Code size | ~8700 functions |

The binary keeps Borland RTTI records in the code segment. A class record is
30 bytes before its name string, and the vtable points back to the record at
`vtable - 0x0c`. This is why the class names below can be recovered even though
the executable has no exported symbols.

## Chapters

1. [Binary map and class catalogue](00-binary-map.md)
2. [File formats and asset pipeline](01-file-formats.md)
3. [Board, movement, and pathfinding](02-board-and-movement.md)
4. [Balls and special pieces](03-balls-and-specials.md)
5. [Scoring, combos, and time bonuses](04-scoring-and-combo.md)
6. [Spawning, probabilities, and the schedule](05-spawning.md)
7. [UI composition and audio](06-ui-and-audio.md)
8. [Open questions and verification backlog](07-open-questions.md)
9. [Live oracle: verified 1.81 behaviour](08-live-oracle.md)
10. [Session handoff and recovery](09-session-handoff.md)
11. [Open issues for the next investigation session](10-open-issues.md)

## Ghidra naming convention

The database now uses readable names instead of `FUN_004xxxxx`. The convention
is `Class__Method` for functions and `Class__vtable` for vtables. Ghidra's
style checker warns about the double underscore; that warning is intentional,
because it keeps the class boundary visible in the decompiler and matches the
notes in this book.

### Renamed functions

| Address | Name | Meaning |
| --- | --- | --- |
| `0x004153b8` | `TBall__Move` | Move a ball along the shortest flooded path |
| `0x00517224` | `TAbstractBoard__Flood` | Start a flood fill from a field |
| `0x00517278` | `TAbstractBoard__RecursiveFlood` | Recursive orthogonal flood |
| `0x00423594` | `TAbstractBoardField__AddNeighbourMoveDistance` | Distance relaxation |
| `0x0051731c` | `TAbstractBoard__SearchAndDissolveRow` | Find and dissolve rows |
| `0x00517ed8` | `TAbstractBoard__DissolveAndCollectBall` | Collect one matching run |
| `0x005181d8` | `TAbstractBoard__ExplodeColor` | Remove every ball of a colour |
| `0x004eab54` | `TFivepStatistics__UpdateScore` | Score a move |
| `0x004c1f60` | `TDissolvedStructure__GetMostFrequentColor` | Dynamite colour |
| `0x004c1c44` | `TDissolvedStructure__GetMaxMultiplier` | Highest multiplier in a row |
| `0x004c2664` | `TFivepStatistics__AddDissolvedStructure` | Add a row and bump the combo |
| `0x004c0340` | `TFivepStatistics__EndMove` | End-of-move combo bookkeeping |
| `0x004c03f8` | `TFivepStatistics__ResetCombo` | Reset the combo streak |
| `0x004c06a4` | `TFivepStatistics__Reset` | Reset all statistics |
| `0x004e77c4` | `TFivepLevel__InitializeBallFactory` | Build the weighted ball table |
| `0x004e7334` | `TFivepLevel__Constructor` | Default level/factory values |
| `0x004bdcdc` | `TBallFactory__AddAvailableBall` | Add a weighted ball type |
| `0x004be7c0` | `TBallFactory__CreateNewBall` | Weighted selection |
| `0x004e4188` | `TFivepLevel__AdvanceSpawnSchedule` | Raise balls-per-move |
| `0x004e4200` | `TFivepLevel__ResetSpawnSchedule` | Reset the schedule |
| `0x004e8268` | `TFivepLevel__RandomBallColor` | Paint-bucket colour |
| `0x004e4314` | `TFivepLevel__GetMinimumRowSize` | Minimum row length |
| `0x004e4324` | `TFivepLevel__IsTimeBased` | Time-mode flag |
| `0x004e436c` | `TFivepLevel__AddTime` | Add seconds |
| `0x0041979c` | `TPaintBucketJoker__SetState` | Repaint the 5x5 area |
| `0x004188f0` | `TPaintBucketJoker__Dissolve` | Bucket dissolve + cascade |
| `0x00419720` | `TDynamiteBarJoker__Dissolve` | Dynamite dissolve |
| `0x00419f90` | `TPropellerJoker__Dissolve` | Fan blow |
| `0x00419acc` | `TBall__BlowToField` | Move a blown ball |
| `0x00419e44` | `THourGlassJoker__Dissolve` | Add 15 seconds |
| `0x004c4180` | `TFivepBlitterFactory__CreateSimpleColoredBallBlitter` | Ball animation factory |
| `0x004c6f08` | `TFivepBlitterFactory__CreateSimpleJokerBlitter` | Joker animation factory |
| `0x004c9bd8` | `TFivepBlitterFactory__CreatePaintBucketBlitter` | Bucket animation factory |
| `0x004cfc0c` | `TFivepBlitterFactory__CreateMultiplicatorBlitter` | Multiplier animation factory |
| `0x004cb240` | `TFivepBlitterFactory__CreateDynamiteBlitter` | Dynamite animation factory |
| `0x004cc8a8` | `TFivepBlitterFactory__CreateMagnetBlitter` | Magnet animation factory |
| `0x004cdf10` | `TFivepBlitterFactory__CreatePropellerBlitter` | Fan animation factory |
| `0x004c8570` | `TFivepBlitterFactory__CreateHourGlassBlitter` | Hourglass animation factory |
| `0x00492780` | `TFivepGame__Constructor` | Game/session constructor |
| `0x004a2a7c` | `TFivepGame__ShowScore` | Score presentation and combo sound |
| `0x0049f788` | `TFivepGame__StartNewGame` | New game / reset |
| `0x00515c04` | `TFivepBlitterFactory__CreateBlitter` | Class dispatch |
| `0x004e69b8` | `TLevelContainer__Constructor` | Level container |
| `0x004e55c8` | `TLevelContainer__LoadLevels` | Load `.fpl`/`.fpt` files |
| `0x00425254` | `TBoard__NextDirection` | Direction iterator |
| `0x00425234` | `TBoard__ResetDirection` | Direction iterator reset |
| `0x00425b00` | `TBoard__GetNeighbourBall` | Neighbour in a direction |

### Labelled vtables

| Address | Label |
| --- | --- |
| `0x00698310` | `TSimpleColoredBall__vtable` |
| `0x00697f3c` | `TMultiplicatorJoker__vtable` |
| `0x00698268` | `TTwoColorBall__vtable` |
| `0x00698084` | `TPaintBucketJoker__vtable` |
| `0x00697fe0` | `TDynamiteBarJoker__vtable` |
| `0x00697df4` | `TPropellerJoker__vtable` |
| `0x00697d50` | `THourGlassJoker__vtable` |
| `0x006981c4` | `TSimpleJoker__vtable` |
| `0x00697e98` | `TMagnetJoker__vtable` |
| `0x00698128` | `TAbstractJoker__vtable` |
| `0x0069cfb0` | `TFivepLevel__vtable` |
| `0x0067d720` | `TFivepBlitterFactory__vtable` |

## Rebuilding the analysis

1. Import `Arcade Lines.exe` into Ghidra with the default x86 32-bit analyzer.
2. Apply the names in the table above (`rename_function_by_address`).
3. Add the plate comments from the chapter text.
4. The RTTI records can be found by searching for the class-name strings and
   subtracting `0x30`; the vtable is the dword at `record + 0x28` when the
   record is reached from a vtable's `-0x0c` slot.

The `.fpl` decryption and `.als` parsing are independent of Ghidra and are
documented in [01-file-formats.md](01-file-formats.md).
