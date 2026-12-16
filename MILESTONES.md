# Milestones

The repository uses git tags as review points. Each tag is a playable build.
Use `git diff <old>..<new>` to see exactly what changed.

| Tag | Focus |
| --- | --- |
| `m0-playable` | First playable SDL3 vertical slice: board, flood-fill movement, path preview, all modes, original art/audio loading, self-test |
| `m1-rules` | Exact colour order, matching, two-colour pairs, row multipliers, combo streak, time bonuses, paint bucket, dynamite, fan, hourglass, spawn weights, deterministic `--rules-test` |
| `m2-hud` | Original HUD caption sprites from the `.als` atlas, deterministic undo (RNG + timer), annotated reverse-engineering book |
| `m3-input-ci` | Press-drag-release movement, CMake presets, Linux/Windows/macOS CI, contributing guide |
| `m4-polish` | Bounded undo history, one clear sound per move, light-blue route cell tint |
| `m5-render` | Native set3 rendering foundation: `.als` skin parsing/selection, set1/set2 fallback, atlas alpha masks, native-size target with integer nearest-neighbour presentation, exact HUD coordinates |
| `m6-menu` | Original `TMainForm` menu: 650x490 black form, 400x240 splash, DFM menu bar and submenus, runtime graphics-size switching, Port Settings; preview balls centred and clears deferred until the move arrives |

## Reviewing a milestone

```bash
git log --oneline --decorate --graph --all
git diff m0-playable..m1-rules --stat
git diff m1-rules..m2-hud -- src/game.cpp
git show m2-hud
```

## Next milestones

| Planned tag | Focus |
| --- | --- |
| `m7-hud` | Section 2: exact `.als` HUD, undo caption/count, clickable sound/music buttons, explosions and fan animation |
| `m8-rng` | Section 4: xoshiro256**/PCG64 RNG, bounded draws, RNG in undo snapshots |
| `m9-quality` | Section 5: real-time audio callback, cached sprites, fixed timestep, tests |
| `m10-release` | Section 6: screenshot set, full verification, packaging and release notes |
| `m11-android-build` | Android Gradle/NDK + vcpkg build, asset extraction, lifecycle and safe-area insets |
| `m12-responsive-board` | Responsive `GameView` + procedural `Backdrop` for portrait/landscape phones and tablets |
| `m13-touch-menu` | Touch controls, `TouchMenu` bottom sheet/drawer, hardware Back handling |
| `m14-touch-dialogs` | Narrow/touch modal dialogs, scrollable forms/rules, soft keyboard `nameEntry` |
| `m15-android-polish` | Launcher icon, `--layout-test` / `layout_matrix.sh`, Android build docs |

## What a milestone should contain

- A working build on at least Linux.
- `--selftest` and `--rules-test` passing.
- A matching update to [`docs/re/`](docs/re/README.md) when a rule changes.
- No original copyrighted assets in the commit.
