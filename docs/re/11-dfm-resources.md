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

Note on `TTUTORIALFORM`: the embedded `TImage` JPEGs appear in the DFM stream
starting with page 5 first, so `tools/extract_assets.py` rotates the list once
when writing `tutorial_page1.jpg` through `tutorial_page5.jpg`.

The first four bytes are `TPF0`.  Each object is a length-prefixed class name,
a length-prefixed instance name, a property list, then child objects.  A
property is a length-prefixed name followed by a typed value; `0` ends the
property list and `0` ends a child list.  Collections are a sequence of
`vaList` items (marker `1`, property list, terminator `0`) followed by a final
`0`.  `tools/` does not need a parser at runtime; this table is reference data
for layout/caption work.

## Main menu captions

`TMAINFORM.MainMenu1` gives the menu tree, and each item's `Tag` is the
`languages.rc` string id used at runtime.  The design-time DFM captions are
overridden by those strings, so the runtime captions are the authoritative
ones:

```text
Game
  New Game
  See Highscores
  Reset Highscores
  See Game Statistics
  Autosave Game
  Show Hints During Game
  Quit
Game Mode
  Kids, Easy, Regular, Regular Lite Edition, Difficult, Pro, Custom, Time Based
  Adjust Custom Game Mode
Graphics Settings
  Graphics Size: Small, Medium, Big
  Style: Standard, Download additional Graphics
Sound Volume
  Music: Off, 10% ... 90%, Full
  Special FX: Off, 10% ... 90%, Full
Help
  How to play
  Strategy Hints
  Detailed Game Rules
  Order Full Version
  ...
```

The port matches these runtime captions.  `Regular Lite Edition` maps to the
shipped Regular Light Edition level, as documented in
`docs/re/01-file-formats.md`.

## Language strings

`languages.rc` starts with `mode=enc`.  Each quoted value is custom-base64
(the same `+-0-9A-Za-z` alphabet as the `.fpl` files) followed by Blowfish-ECB
blocks.  The key is the 48-character string at `0x006a2765`:

```text
faFf3Za3toHJany26yvaH1U90oI9aQ8yzWyn1qnnMyp7
```

Unlike `.fpl`, the values have no `enc10` prefix.  Decode, decrypt each 8-byte
block, and strip the final PKCS#5-style padding byte.  The numeric field before
each value is the string id used by the DFM `Tag` properties.  The first block
is English; the file also contains German and Italian tables.

Useful ids: 5 `Game Settings`, 6 `Game Mode`, 27 `Regular Lite Edition`,
30 `Style`, 33 `Strategy Hints`, 37 `Detailed Game Rules`, 572
`Graphics Settings`, 573 `Standard`, 574 `Download additional Graphics`,
900 `Sound Volume`, 901 `Music`, 902 `Special FX`.

## Game Over

`TGAMEOVERFORM` is a 333x268 client area (the live window measures about
339x295 including the Win32 border and title bar):

| Control | Position | Caption |
| --- | --- | --- |
| `Image1` | 8,8 320x119 | runtime bitmap |
| `Label4` | 8,136 | `Highest-Scoring Move:` |
| `Label10` | 144,136 | value |
| `Label1` | 8,168 321x33 | score |
| `Label2` | 8,208 321x25 | best / message |
| `Button1` | 128,240 75x25 | tag 64 (OK) |
| `Button2` | 216,240 113x25 | `More Statistics` |

`Image1.Picture.Data` is a Delphi `TJPEGImage` stream: a short string
`TJPEGImage`, a 32-bit payload length, then a 320x119 JPEG.  It is not a file
in `resources/`; `tools/extract_assets.py` unpacks the shipped UPX executable
temporarily, walks the `RT_RCDATA` tree, finds `TGameOverForm`, and writes the
JPEG to `resources/gameover.jpg` (10,067 bytes).  Pass `--upx` when the
unpacker is not on `PATH`.

The port draws this composition proportionally inside the game canvas: the
reference 333x268 rectangle is scaled by the skin size (with a 0.70 floor for
set1), the bitmap is blitted into the image rectangle, and the two buttons are
port-rendered bevels rather than native VCL controls.  At set3 the result is
1:1 with the original dialog.  OK closes the modal to the finished board;
More Statistics opens the statistics screen.  The original runtime bug where
`Label10` overlaps the end of `Label4` is not reproduced: the label shrinks a
point when needed so both strings stay readable.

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

The port now reproduces this general tab from in-memory counters:
highest-scoring move, longest row, biggest combo, average row length,
average points per row, average points per move, total moves, total rows,
total balls dissolved, and total points.  The counters are snapshotted with
undo and saved in the `ALGAME 3` session.  The row-length/combo charts and the
all-time table remain reconstructions.

## Highscores

`THIGHSCOREFORM` is a 626x410 dialog titled `Top Ten Highscores`:

| Control | Position | Notes |
| --- | --- | --- |
| `Panel2` | 8,8 270x281 | local scores pane |
| `Label2` | 13,16 | `Local Highscores:` |
| `ListView1` | 15,96 256x186 | columns Name 119, Date 57, Points 70 |
| `Panel3` | 287,8 332x281 | internet scores pane |
| `Label3` | 292,16 | `Internet Highscores:` |
| `Panel7` | 294,96 318x186 | columns Name 94, Country 90, Date 60, Points 70 |
| `Panel5` | 8,288 611x49 | difficulty radios |
| `Panel6` | 8,352 611x20 | date radios |
| `Button1` | 96,380 75x25 | `OK` |
| `Button2` | 192,380 329x25 | download button |
| `Button3` | 544,380 75x25 | `Help` |

The eight difficulty radios use the original captions and map to the port's
mode handles: Kid's Mode 0, Easy 1, regular 2, difficult 3, pro 4, Normal
Light 5, Custom 6, time-based 7.  The date filter offers this month or
all-time.

The port now draws this form proportionally from the 626x410 reference,
including the two list views, radio groups, and button strip.  The local table
stores `mode, score, name, date` (tab-separated; the old `mode score` format
still loads) and shows the selected difficulty and date range.  Names come
from the OS user name with a `Player` fallback.  The internet pane is present
for layout fidelity but deliberately offline: its download button only sets
an explanatory notice, and no score is uploaded.
