# Arcade Lines - Open Source Port

> This project is not affiliated with Lobstersoft.
> Arcade Lines and its assets remain the property of their respective owners.

## Status

The current version is a playable vertical slice with:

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

Or use the cross-platform wrapper script:

```bash
./build.sh -p linux -t      # Linux Release + CTest
./build.sh -p windows       # Windows x64 (MinGW-w64 or native vcpkg)
./build.sh -p android       # Android arm64-v8a debug APK
```

### Android

See [docs/android.md](docs/android.md) for SDK/NDK/vcpkg setup, building `app-debug.apk`, sideloading via `adb`, and desktop simulation flags (`--form-factor`, `--insets`, `--layout-test`).

## Original data

The port can read the original game data directly from an extracted
Arcade Lines installation. It looks for:

```text
resources/Blue Star_Set3.als      # preferred: 1273x890, 80px cells
resources/Blue Star_Set2.als      # fallback:   913x638, 57px cells
resources/Blue Star_Set1.als      # fallback:   578x404, 36px cells
resources/bluestar_set{1,2,3}_balls.tga
resources/bluestar_set{1,2,3}_alphas.tga
resources/bluestar_set3_background.tga
resources/bluestar_fonts.tga
resources/bluestar_set3_A_fonts.tga
sound/*.ogg
sound/Cosmic.XM
fpl/*.fpl
```

1. Run the game with `--data /path/to/Arcade Lines` (the folder containing
   `resources/`, `sound/`, and `fpl/`).
2. Copy the data locally (git-ignored):

```bash
python3 tools/extract_assets.py --src /path/to/extracted/app
```

This creates `assets/original/` with the original files. The game auto-detects
`assets/original/` when run from the repository root.

If no original data is found, the game runs with placeholder art and
the built-in mode parameter table.

The code is licensed under the **GNU General Public License v3.0 or later**.
See `LICENSE`.

The original Arcade Lines assets are not included and are not covered by this
license. You must obtain them from your own copy of the game.
