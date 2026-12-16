# Contributing

Thanks for helping. The project has two goals that sometimes pull in
different directions:

1. **Fidelity** - reproduce the original Arcade Lines 1.81 rules, look, and
   sound.
2. **Modernity** - build cleanly on Linux, Windows, and macOS, scale to
   high-DPI displays, and stay maintainable.

When they conflict, fidelity wins for gameplay and the original assets, and
modernity wins for the shell around them (windowing, input, packaging).

## Build

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
./build/arcade-lines
```

or:

```bash
make -j
./arcade-lines
```

## Test

```bash
# Headless pathfinder + random-play checks for every mode.
SDL_VIDEODRIVER=offscreen ./arcade-lines --selftest

# Deterministic scoring, matching, and special-piece checks.
SDL_VIDEODRIVER=offscreen ./arcade-lines --rules-test

# Visual smoke tests.
SDL_VIDEODRIVER=offscreen ./arcade-lines --screenshot /tmp/game.bmp --screen game

# Responsive phone/tablet layout assertions and screenshot matrix.
SDL_VIDEODRIVER=offscreen ./build/arcade-lines --layout-test
./tools/layout_matrix.sh
```

For Android setup and APK builds, see [docs/android.md](docs/android.md).

`--selftest` and `--rules-test` must pass before a pull request is merged.
Add a `--rules-test` case whenever you change a rule.

## Fidelity workflow

1. **Find the rule in the binary.** Use the Ghidra project and the naming
   table in [`docs/re/README.md`](docs/re/README.md). Rename the function and
   add a plate comment.
2. **Write it down.** Add or update the relevant chapter in
   [`docs/re/`](docs/re/README.md). Include the address, the pseudo-code, and
   the observed behaviour.
3. **Add a deterministic test.** Extend `App::rulesTest()` in `src/main.cpp`
   with a fixed board and the expected score, time bonus, or board state.
4. **Implement it.** Keep the code close to the pseudo-code in the book so the
   two can be reviewed side by side.
5. **Verify.** Run `--rules-test`, `--selftest`, and a screenshot.

## Asset policy

- Never commit original Arcade Lines art, audio, levels, or help files.
- Keep them in `assets/original/`, which is git-ignored.
- The only committed asset is the open-source Noto Sans font, with its OFL
  license in `assets/fonts/OFL.txt`.
- The port must still run with placeholder art when the original data is
  absent.

## Code style

- C++20, no compiler-specific extensions.
- 4-space indentation, `snake_case` for locals, `PascalCase` for types,
  trailing underscore for private members.
- Prefer small, named helpers over long functions when the logic is a
  recovered rule (for example `applyBucket`, `applyFan`, `mostFrequentColor`).
- Keep comments about the original behaviour next to the code that implements
  it, and link to the matching `docs/re/` section.

## Git milestones

The repository uses tags as milestones:

- `m0-playable` - first playable vertical slice.
- `m1-rules` - exact matching, scoring, specials, and spawn weights.
- `m2-hud` - original HUD caption sprites and deterministic undo.

Use `git diff m1-rules..m2-hud` to review a milestone. New work should be a
small commit on top of the latest tag, with the book updated in the same
change when a rule changes.
