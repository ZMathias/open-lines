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
| `m3-audio` | Verify the event→sound map, music loop/volume, and BASS-equivalent overlap |
| `m4-platform` | CI matrix, CMake presets, Windows/macOS packaging, Wayland/X11 smoke tests |
| `m5-modern` | Controller support, accessibility, localization, high-DPI polish |
| `m6-release` | AppImage/Flatpak, Windows zip/installer, macOS dmg, release notes |

## What a milestone should contain

- A working build on at least Linux.
- `--selftest` and `--rules-test` passing.
- A matching update to [`docs/re/`](docs/re/README.md) when a rule changes.
- No original copyrighted assets in the commit.
