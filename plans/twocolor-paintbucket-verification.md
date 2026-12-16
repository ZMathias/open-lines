# Plan: Verify & Fix Two-Color Ball Paint Bucket Behavior via REA

## Context & Problem Statement

In gameplay (`Arcade Lines - Custom`, `664 PTS`), a visually **Green/Yellow** Two-Color ball failed to clear in a vertical 5-ball Green column (`[Green, Green/Yellow, Green, Green, Green]`). Enabling **Style → Colorblind Symbols** revealed the piece had internal state **`B/Y` (`color = 1` Blue, `color2 = 4` Yellow)**.

Concrete mechanism in the current port:
- `Game::paintBucketSetState()` (`src/game.cpp`) updates nearby `PieceKind::TwoColor` balls with `p.color = newColor;` while leaving `p.color2` unchanged.
- `BoardRenderer::pieceSprite()` (`src/board_renderer.cpp`) selects the sprite purely from `p.color2` (`3` → `twocolorbluewhite`, `4` → `twocolorgreenyellow`, else → `twocolorredorange`).
- `assets/original/resources/bluestar_set3_balls.tga` and `Blue Star_Set{1,2,3}.als` contain **only 3 Two-Color sprites** (`twocolorredorange`, `twocolorgreenyellow`, `twocolorbluewhite`)—there are no sprites for arbitrary repainted pairs such as Blue/Yellow.

Leaving a piece visibly Green/Yellow while its logic is Blue/Yellow makes the board misleading unless Colorblind Symbols are enabled. We need to verify cleanly via **REA** what `Arcade Lines.original.exe` actually executes, then update the port (and `docs/re/` if earlier RE notes misread the binary).

---

## Prerequisites

1. **Original binary / Ghidra database available locally:**
   - Binary: `Arcade Lines.original.exe` (`sha256: c0cb18a5c194ee97b9d1c9a2ad7d9b6dce3799aa9e6123c3bc08bfc92c8bacfe`, image base `0x00400000`, per `docs/re/symbols.json`).
   - Or existing Ghidra project noted in `docs/re/08-live-oracle.md` (`/home/archvm/workspace/arcadelines.gpr` + `.rep`).
2. **REA native provider configured:**
   - Install/point `GHIDRA_INSTALL_DIR` to Ghidra `>= 12.1`, confirm `rea doctor --json` reports `ghidra` healthy and client registration aligned (or use the `rea` CLI directly).

---

## Step 1 — Static Binary Investigation with REA

Open `Arcade Lines.original.exe` in REA (`open_binary`), ensure symbols from `docs/re/symbols.json` / `tools/ApplyArcadeLinesSymbols.java` are loaded, and decompile the following call chain:

1. **`0x0041979c` (`TPaintBucketJoker__RepaintNeighbors`)**
   - Inspect the type check on each neighbor ball in the 5×5 Chebyshev-2 region (`IsColored()` `+0x38` vs explicit RTTI/vtable checks against `TTwoColorBall__vtable` `0x00698268` and `TSimpleColoredBall__vtable` `0x00698310`).
   - Confirm what it actually writes/replaces:
     - Does it write only field `+0x1e8` on any `TColoredBall`?
     - Does it branch on `TTwoColorBall` and skip it?
     - Does it replace the board cell with a new `TSimpleColoredBall` (`Regular`) or overwrite both color fields?
   - Inspect how the visual blitter is updated when color changes (e.g., whether a new blitter is created from `TFivepBlitAnimatorFactory` or an existing blitter reads `+0x1e8`).

2. **`0x004188f0` (`TPaintBucketJoker__Dissolve`)**
   - Trace the loop from random color selection (`0x004e8268` `TFivepLevel__RandomBallColor`) into `RepaintNeighbors` and the subsequent cascade `SearchAndDissolveRow` (`0x0051731c`).
   - Check if any special handling exists for `TTwoColorBall` in `Dissolve` or `SearchAndDissolveRow` after repainting.

3. **`TTwoColorBall` Vtable (`0x00698268`) & Blitter Creation (`0x004c4180` area)**
   - Inspect all virtual slots of `TTwoColorBall__vtable` (`+0x38 IsColored`, `+0x44 FitsTogetherWith`, `+0x48 Dissolve`, `+0x58` blitter/serialization, `+0x5c GetSecondColor`).
   - Check the blitter factory method for `TTwoColorBall` to confirm whether the rendered sprite is fixed to the 3 `.als` names (`set3_twocolor*`) or driven dynamically by color fields.

4. **Save/Load Check (`0x004a2348` `SaveLastGame`, `0x004a2610` `LoadLastGame`, `0x00515c04` `DeserializeChildObject`)**
   - Verify whether `TTwoColorBall` persists two independent color fields or only its subclass/pair identity in `lastgame.txt`.

---

## Step 2 — Live Oracle Confirmation (If Any Ambiguity Remains)

Using the Wine/Xvfb setup in `tools/oracle/env.sh`:
1. Place a `Green/Yellow` `TTwoColorBall` within Chebyshev distance ≤ 2 of a `PaintBucket` and clear a line containing that `PaintBucket`.
2. Capture before/after screenshots (`tools/oracle/capture.py`):
   - Observe whether the `Green/Yellow` ball becomes a solid single-color regular ball, stays `Green/Yellow`, or behaves unexpectedly.
3. Move 4 `Green` balls into a line with that ball (and separately test 4 balls of the rolled color if known) to verify whether it still matches `Green`, switches to `newColor` only, or exhibits partial-color mismatch.

---

## Step 3 — Apply Fix Based on Findings

Choose the matching outcome and update code + docs cleanly:

- **Case A — Original converts `TTwoColorBall` to solid `TSimpleColoredBall(newColor)`:**
  - Update `Game::paintBucketSetState()` in `src/game.cpp` so `PieceKind::TwoColor` converts to `PieceKind::Regular` with `p.color = newColor; p.color2 = -1;`.
  - Update `docs/re/03-balls-and-specials.md` and `docs/re/07-open-questions.md` with corrected disassembly notes.

- **Case B — Original skips `TTwoColorBall` (leaves it unchanged):**
  - Remove the `PieceKind::TwoColor` branch in `Game::paintBucketSetState()` (`src/game.cpp`).
  - Update `docs/re/03-balls-and-specials.md` and `docs/re/07-open-questions.md`.

- **Case C — Original truly mutates only `+0x1e8` while keeping the fixed sprite:**
  - Document the confirmed original bug in `docs/re/03-balls-and-specials.md`, and decide explicitly in the port whether to:
    1. Convert repainted `TwoColor` to `Regular(newColor)` for visual honesty, **or**
    2. Dynamically composite two colored halves in `BoardRenderer` whenever `(p.color, p.color2)` is not one of the 3 original pairs (`(1,3)`, `(2,6)`, `(5,4)`).

---

## Step 4 — Tests & Verification

1. Update the Paint Bucket Two-Color test in `App::rulesTest()` (`src/app.cpp`) to assert the verified rule.
2. Run full verification:
   ```bash
   ./build.sh -p linux -t
   ./build.sh -p android
   ```
3. Visually verify a Paint Bucket + Two-Color repaint scenario both normally and with **Colorblind Symbols** enabled to confirm visual sprite and match state agree 100%.
