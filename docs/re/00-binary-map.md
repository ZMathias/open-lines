# 00 - Binary map and class catalogue

## Segments and conventions

The executable is a 32-bit PE built with Borland C++ Builder 4. The image base
is `0x00400000`. Game code lives roughly in `0x00400000–0x00520000`; the
Borland VCL and third-party code (BASS, VCL controls, networking) fill the
rest.

Borland stores C++ RTTI in the code segment. For a class `C`:

- the class-name string is at `record + 0x30`;
- the record starts 30 bytes before the name;
- a vtable's `-0x0c` slot contains the record address;
- the vtable's `+0x00` slot is the first virtual method.

This means a class can be recovered by finding the name string, subtracting
`0x30`, then searching for the little-endian record address in the data
segment. Every vtable in the table below was recovered that way.

## Class hierarchy

```text
TBall
├── TColoredBall
│   ├── TSimpleColoredBall          (ordinary marble)
│   └── TTwoColorBall               (two-colour marble)
├── TDecoratorBall                  (base for visual decorators)
└── TAbstractJoker
    ├── TSimpleJoker                (wildcard joker)
    ├── TPaintBucketJoker
    ├── TDynamiteBarJoker
    ├── TMultiplicatorJoker         (3x / 6x / 9x)
    ├── TMagnetJoker                (present, never spawned)
    ├── TPropellerJoker             (fan)
    └── THourGlassJoker
```

Supporting classes:

| Class | Role |
| --- | --- |
| `TBallFactory` | Weighted ball table and weighted selection |
| `TPreviewBallBuffer` | Queue of upcoming balls |
| `TBallInjector` | Drops preview balls onto the board |
| `TDissolvedStructure` | One dissolved row: balls, type, multiplier |
| `TFivepStatistics` | Score, combo, dissolved structures, time |
| `TComboCounter` | Combo display/state |
| `TFivepLevel` | Level parameters **and** ball-factory probabilities |
| `TLevelContainer` | Loads `.fpl`/`.fpt` files |
| `TFivepGame` | Session, board, input, sound, score display |
| `TFivepBlitAnimatorFactory` | Creates the per-ball animation objects |

`TFivepLevel` is interesting: the level parameters live at `+0x130…+0x170`
and the factory probabilities at `+0x178…+0x194`. The same object is both the
level and the ball factory. That is why `TFivepLevel__vtable` is at
`0x0069cfb0`, the address the factory constructor writes.

## Important vtable slots

The exact slot numbers differ slightly between the primary and secondary
vtables. The following slots are stable on the primary vtable of every ball:

| Offset | Index | Meaning |
| --- | ---: | --- |
| `0x24` | 9 | `IsMovable` - `1` by default (`0x0041bea4`), `0` for `TPropellerJoker` (`0x004df61c`) |
| `0x2c` | 11 | `Move` - animate along a path (`0x004153b8`) |
| `0x30` | 12 | `IsJoker` - `1` for every special (`0x004df49c`), `0` for coloured balls (`0x0041bec4`) |
| `0x38` | 14 | `IsColored` - `1` for `TColoredBall` (`0x0041bed4`), `0` otherwise (`0x0041c0f8`) |
| `0x40` | 16 | `GetScoreMultiplier` - `1` (`0x0041bee4`), or `3`/`6`/`9` for multiplicators (`0x004df978`) |
| `0x44` | 17 | `FitsTogetherWith` - row compatibility (`0x00417df4` / `0x00417fa4`) |
| `0x48` | 18 | `Dissolve` - special effect called by the row dissolver (`0x0041bef0` `TBall__DissolveNoop` for regular/two-colour/joker/multiplicator/propeller/magnet; implemented by paint bucket, dynamite, hourglass) |
| `0x4c` | 19 | `TriggerHint` - offer special hint (`0x0041bef8` no-op default) |
| `0x50` | 20 | `ProcessAction` - per-turn action called every turn by `TFivepGame__ProcessPropellers` (`0x004a3b24`) in `StepTurnState` states 6 & 7 (`0x00419f90` `TPropellerJoker__ProcessAction`; `0x0041bf00` `TBall__ProcessActionNoop` / `0x00419e3c` `TMagnetJoker__ProcessAction` return `0`) |
| `0x54` | 21 | `GetMaxInstancesOnBoard` - board cap checked by `TBallFactory__CreateNewBall` (`0x0041b440` returns `10000`; `0x004df624` `TPropellerJoker__GetMaxInstancesOnBoard` returns `2`) |
| `0x58` | 22 | `DeserializeChildObject` / blitter dispatch |
| `0x5c` | 23 | `GetSecondColor` |

`FitsTogetherWith` (`0x00417df4`) is the authoritative matching rule:

- a coloured ball matches if either of its two colours equals either colour of
  the other ball;
- a non-coloured ball is accepted when the “allow joker” flag is set, and the
  special’s `+0x44` entry (`0x00417fa4`) returns true for every special and
  for coloured balls.

The practical result: **regular balls match by colour, two-colour balls match
either colour, and every special is a wildcard**. A row still needs at least
one real base colour; a row made only of wildcards is rejected.

## Colour indices

The original colour order is not the order used by the first port. It is:

| Index | Name | Sprite |
| --- | --- | --- |
| 0 | black | `set1_black` |
| 1 | blue | `set1_blue` |
| 2 | red | `set1_red` |
| 3 | white | `set1_white` |
| 4 | yellow | `set1_yellow` |
| 5 | green | `set1_green` |
| 6 | orange | `set1_orange` |
| 7 | lblue | `set1_lblue` |
| 8 | purple | `set1_purple` |

The two-colour pairs are fixed:

| First | Second | Sprite |
| --- | --- | --- |
| 1 | 3 | `set1_twocolorbluewhite` |
| 2 | 6 | `set1_twocolorredorange` |
| 5 | 4 | `set1_twocolorgreenyellow` |

## Ball handles

The factory uses small integer handles. They appear in the preview buffer and
in the ball constructors.

| Handle | Ball |
| --- | --- |
| `1…n` | regular colours |
| `10` (`0x0a`) | simple joker |
| `11` (`0x0b`) | multiplicator 3x |
| `12` (`0x0c`) | multiplicator 6x |
| `30` (`0x1e`) | multiplicator 9x |
| `20` (`0x14`) | blue/white |
| `21` (`0x15`) | red/orange |
| `22` (`0x16`) | green/yellow |
| `25` (`0x19`) | paint bucket |
| `31` (`0x1f`) | dynamite |
| `32` (`0x20`) | propeller / fan |
| `33` (`0x21`) | hourglass |

The magnet (`TMagnetJoker`) has a class, vtable, blitter, and an unused `+0x50`
stub (`TMagnetJoker__ProcessAction` at `0x00419e3c` returning `0`), but no
handle is added in `TFivepLevel__InitializeBallFactory`. It is dead content in
1.81.

## RTTI records

| Class | Record | Name string | Primary vtable |
| --- | --- | --- | --- |
| `TBall` | `0x00417ebc` | `0x00417eec` | `0x0041b574` |
| `TColoredBall` | `0x00417f40` | `0x00417f70` | `0x00417ebc`* |
| `TSimpleColoredBall` | `0x004b2344` | `0x004b2374` | `0x00698310` |
| `TTwoColorBall` | `0x004b2410` | `0x004b2440` | `0x00698268` |
| `TSimpleJoker` | `0x004b23ac` | `0x004b23dc` | `0x006981c4` |
| `TPaintBucketJoker` | `0x004b24dc` | `0x004b250c` | `0x00698084` |
| `TDynamiteBarJoker` | `0x004b2474` | `0x004b24a4` | `0x00697fe0` |
| `TPropellerJoker` | `0x004df270` | `0x004df2a0` | `0x00697df4` |
| `THourGlassJoker` | `0x004df208` | `0x004df238` | `0x00697d50` |
| `TMultiplicatorJoker` | `0x004df33c` | `0x004df36c` | `0x00697f3c` |
| `TMagnetJoker` | `0x004df2d8` | `0x004df308` | `0x00697e98` |
| `TAbstractJoker` | `0x004b2ef8` | `0x004b2f28` | `0x00698128` |

\* The `TColoredBall` primary-vtable field is the base-class link; its own
vtable is the one the constructor writes, `0x00417ebc` is the record link.
The exact pointer chain is easier to follow in Ghidra than in a table.

## How the classes were found

1. Search strings for `FivepClones::T`.
2. For each name, read 30 bytes before it; that is the RTTI record.
3. Search the data segment for the record address; the hit is the vtable’s
   `-0x0c` slot, so `vtable = hit + 0x0c`.
4. Dump the vtable and follow the function pointers.
5. Decompile the constructor to see which fields are initialised and which
   strings it references (`TPaintBucketJoker::SetState`, etc.).

This procedure is repeatable and is the basis for the naming table in
[README.md](README.md).
