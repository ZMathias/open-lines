# Arcade Lines — Open Source Port

A clean-room, cross-platform C++20/SDL3 reimplementation of **Arcade Lines 1.81**
by Lobstersoft / Adrian Grigore. The goal is to preserve the original 9×9
puzzle gameplay, art, sound, and feel while making the game easy to build,
run, and modernize on Linux, Windows, and macOS.

This is an **OpenTTD-style** port: the repository contains the engine, game
logic, and open-source placeholder assets. The original art, audio, and level
files are **not** committed. You point the game at your own Arcade Lines
installation (or copy its data into the git-ignored `assets/original/` folder).

> This project is not affiliated with Lobstersoft or Adrian Grigore.
> Arcade Lines and its assets remain the property of their respective owners.

## Status

The current version is a playable vertical slice with:

- 9×9 board, click/click movement through connected empty cells (the ball can turn corners), light-blue path preview
- 5+ matching in rows, columns, and diagonals
- Exact original colour order, two-colour pairs, score table, row multipliers, combo streak, and time bonuses
- Joker, two-color pieces, fan, dynamite, paint bucket, multipliers, hourglass
- Exact original spawn weights (`2000 / colours` regular weight, `prob * 10` specials)
- All eight original mode parameter sets (decrypted from `fpl/*.fpl`)
- Additional-ball schedule reproduced from the original binary logic
- Time-based mode with row/combo time bonuses and hourglass
- Undo, highscores, settings, help, pause, game-over screens
- Original background, ball atlas, bitmap font, OGG sound effects
- Original `Cosmic.XM` music via libopenmpt
- Placeholder art fallback if the original data is missing
- High-DPI, resizable, letterboxed logical canvas
- Colorblind letters, reduced-motion mode

## Requirements

- C++20 compiler
- CMake 3.20+ or GNU Make
- SDL3
- SDL3_ttf
- libopenmpt
- libvorbis / libogg

On Arch Linux:

```bash
sudo pacman -S cmake sdl3 sdl3_ttf libopenmpt libvorbis
```

On Debian/Ubuntu the package names vary; use your distribution’s SDL3 and
libopenmpt development packages.

## Build

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
./build/arcade-lines
```

or, without CMake:

```bash
make -j
./arcade-lines
```

## Original data

The port can read the original game data directly from an extracted
Arcade Lines installation. It looks for:

```text
resources/Blue Star_Set1.als
resources/bluestar_set1_balls.tga
resources/bluestar_set3_background.tga
sound/*.ogg
sound/Cosmic.XM
fpl/*.fpl
```

Use one of these options:

1. Run the game with `--data /path/to/Arcade Lines` (the folder containing
   `resources/`, `sound/`, and `fpl/`).
2. Copy the data locally (git-ignored):

```bash
python3 tools/extract_assets.py --src /path/to/extracted/app
```

This creates `assets/original/` with the original files. The game auto-detects
`assets/original/` when run from the repository root.

The `.fpl` mode files are decrypted at runtime with the Blowfish-compatible
reader in `src/blowfish.cpp`. A pre-decrypted `fpl_dec/` folder is used if
present. If no original data is found, the game runs with placeholder art and
the built-in mode parameter table.

## Movement

A selected piece can roll to **any reachable empty cell**, not just in a
straight line. The route is a 4-connected path through empty cells, so it can
turn corners. Hovering an empty cell while a piece is selected draws the route
in light blue.

This matches the original engine's `TAbstractBoard::Flood` /
`RecursiveFlood` / `AddNeighbourMoveDistance` pathfinding. See
[`docs/movement.md`](docs/movement.md) for the short version, and
[`docs/re/02-board-and-movement.md`](docs/re/02-board-and-movement.md) for the
full annotated analysis.

## Reverse-engineering book

The recovered rules, class map, vtable slots, file formats, scoring tables,
spawn weights, and open questions are documented in
[`docs/re/`](docs/re/README.md). The Ghidra database uses readable names such
as `TAbstractBoard__SearchAndDissolveRow` and `TDynamiteBarJoker__Dissolve`;
the naming table is in the book's index.

The most useful chapters for contributors are:

- [Ball and special-piece rules](docs/re/03-balls-and-specials.md)
- [Scoring and combo tables](docs/re/04-scoring-and-combo.md)
- [Spawn weights and schedule](docs/re/05-spawning.md)

## Controls

- **Left click** a piece, then any reachable empty cell. The light-blue path preview shows the route; the ball can turn corners but cannot pass through other pieces.
- **Right click** cancel selection
- **Ctrl+Z** undo
- **Esc** pause / back
- **F11** fullscreen
- **M** music on/off
- **F1** help

## Modes

The eight original level files are loaded as:

| Handle | Mode |
|---|---|
| 0 | Kids |
| 1 | Easy |
| 2 | Regular |
| 3 | Difficult |
| 4 | Pro |
| 5 | Regular Light Edition |
| 6 | Custom / extra |
| 7 | Time Based |

The mapping is inferred from the original menu/level data; the parameters
themselves come directly from the decrypted `.fpl` files.

## Project layout

```text
src/
  main.cpp       SDL3 app, UI, rendering, input
  game.cpp       board, matching, scoring, specials, schedule
  level.cpp      .fpl / decrypted XML parser, built-in fallback
  assets.cpp     .als parser, image/font/audio loading, placeholders
  audio.cpp      OGG + libopenmpt mixer
  blowfish.cpp   original .fpl compatibility reader
tools/
  extract_assets.py
docs/
  movement.md    short movement note
  re/            annotated reverse-engineering book
assets/
  fonts/         open-source UI font (Noto Sans, OFL)
  original/      your local original data (git-ignored)
```

## License

The code is licensed under the **GNU General Public License v3.0 or later**.
See `LICENSE`.

The original Arcade Lines assets are not included and are not covered by this
license. You must obtain them from your own copy of the game.
