# DFM resources

The VCL forms are embedded as `RT_RCDATA` (resource type 10) in
`Arcade Lines.exe`.  They use the Delphi text form stream (`TPF0`) and can be
extracted without running the program.

## Extraction

The PE resource directory starts at RVA `0x300000` (file offset `0x2f8000`).
Type `10` contains the forms:

| Resource | Size | File offset |
| --- | ---: | ---: |
| `TMAINFORM` | 12647 | `0x323850` |
| `THIGHSCOREFORM` | 7333 | `0x3070a8` |
| `TFIVEPSTATISTICSFORM` | 7103 | `0x3027d4` |
| `TGAMEOVERFORM` | 11538 | `0x304394` |
| `TLEVELSELECTIONFORM` | 866 | `0x3234ec` |
| `TINGAMENAGFORM` | 102437 | `0x309074` |
| `TNAME_ENTER` | 4580 | `0x32c2e4` |

The first four bytes are `TPF0`.  Each object is a length-prefixed class name,
a length-prefixed instance name, a property list, then child objects.  A
property is a length-prefixed name followed by a typed value; `0` ends the
property list and `0` ends a child list.  Collections are a sequence of
`vaList` items (marker `1`, property list, terminator `0`) followed by a final
`0`.  `tools/` does not need a parser at runtime; this table is reference data
for layout/caption work.

## Main menu captions

`TMAINFORM.MainMenu1` gives the exact 1.81 menu tree.  The port matches the
top-level captions and the difficulty names:

```text
Game
  New Game
  See Highscores
  Reset Highscores
  See Game Statistics
  Autosave Game
  Show Hints During Game
  Quit
Game Difficulty
  Kids, Easy, Regular, Classic, Difficult, Pro, Custom, TimeBased
  Adjust Custom Level
Graphics Settings
  Graphics Size: Small, Medium, Big
  Skins: Standard, Get More Graphics
Sound Volume
  Music Volume: Off, 10% ... 90%, Full
  Music Volume: Off, 10% ... 90%, Full
Help
  How to play
  Strategy Hints
  Detailed Game Rules
  Order Full Version
  ...
```

The shipped 1.81 build labels the second volume submenu `Music Volume` as
well; the port keeps `Music` and `Special FX` because that is what the two
handlers actually control.  The port's `Classic` entry maps to the shipped
Regular Light Edition level, as documented in `docs/re/01-file-formats.md`.

## Game Over

`TGAMEOVERFORM` is a 339x235 dialog:

| Control | Position | Caption |
| --- | --- | --- |
| `Image1` | 8,8 320x119 | runtime bitmap |
| `Label4` | 8,136 | `Highest-Scoring Move:` |
| `Label10` | 144,136 | value |
| `Label1` | 8,168 321x33 | score |
| `Label2` | 8,208 321x25 | best / message |
| `Button1` | 128,240 75x25 | tag 64 |
| `Button2` | 216,240 113x25 | `More Statistics` |

The port currently draws a full-canvas overlay rather than this dialog.  The
overlay is a deliberate reconstruction until the live-oracle pass captures the
runtime bitmap and the button behaviour.

## Statistics

`TFIVEPSTATISTICSFORM` is a tabbed form with two charts and these fields:

```text
Highest-Scoring Move:
Longest Row Length:
Average Row Length:
Biggest Combo Scored:
Average Points per Row:
Average Points Per Move:
Total Moves Made:
Total Rows Built:
Total Balls Dissolved:
Total Points Scored:
```

The port shows the current game's score, moves, combo, undo count, and best
score.  The full all-time statistics/chart form remains a reconstruction.

## Highscores

`THIGHSCOREFORM` is a two-pane form: a local `TListView` and an internet
`TListView` (name, country, date, stage, points), with difficulty radio
buttons (Easy, regular, difficult, Custom, time-based, Kid's Mode, Normal
Light, pro) and a date filter (this month / all-time).  The port keeps a
simple per-mode top-ten text table; the exact list view layout and the
internet submission path are not reproduced.
