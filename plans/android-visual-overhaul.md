# Plan: Android Visual & Portrait Layout Overhaul

## 1. Deep Analysis of the Screenshot & Codebase

Measuring the `923×2000` portrait Android screenshot directly against `assets/original/resources/bluestar_set3_background.tga`, `assets/original/resources/bluestar_schriftzug.tga`, `src/assets.cpp`, `src/backdrop.cpp`, `src/game_view.cpp`, `src/board_renderer.cpp`, and `third_party/SDL/android-project/app/src/main/java/org/libsdl/app/SDLSurface.java` reveals four distinct root causes behind every visual issue:

### A. Visible Sprite Borders & Mismatched Background Fill Colors

Every HUD sprite in the Blue Star asset pack is stored as an **opaque RGB image (`alpha = 255`)** with the original `1273×890` desktop gradient baked into its padding pixels:

| Element | Source Location | Baked BG Color (RGB) | Portrait BG Behind It | Visual Artifact |
|---|---|---|---|---|
| **Title (`title0`)** | `bluestar_schriftzug.tga` `(0,0,287,170)` | `(147,160,176)` → `(139,156,174)` | `(141,156,177)` → `(132,152,176)` | Pale grey-blue rectangular box around "Arcade Lines" |
| **Score caption** | `sheet` `(838,128,156,62)` | `(141,156,175)` (from `(78,198)`) | `(135,152,175)` | Faint rectangular box around "Score:" |
| **Next Balls caption** | `sheet` `(848,352,111,84)` | `(115,138,169)` (right-side blue) | `(138,156,178)` (left-side light grey) | **Glaring dark-blue rectangle** around "Next Balls:" |
| **Sound / Music buttons** | `sheet` `(506..677,709,85,85)` | `(131..135,151..153,173)` | `(116..125,143..146,173..176)` | Two obvious square boxes around the circular buttons |
| **Score / Time plate** | `sheet` `(26,266,264,83)` | `(143,159,174)` / `(150,161,179)` | Varies across width | Baked corner triangles outside the `r ≈ 13px` rounded pill |
| **Next Balls well** | `sheet` `(1099,132,132,708)` | `(109,139,175)` / `(92,129,173)` | `(138,156,178)` → `(112,138,174)` | Light-blue corner/edge artifacts; 9-slicing a tall `132×708` vertical strip into a wide horizontal bar stretches corners asymmetrically |
| **Board bezel** | `sheet` `(323,105,740,740)` | `(138,155,173)` TL, `(42,58,74)` BR | Mid gradient | Dark corner pixels and seam around the `r ≈ 4px` rounded bezel corners |

Note: The original artist packed `scorecaption0`, `previewcaption0`, `timecaption0`, and the `sound`/`music` buttons **inside the board region `(333,116)..(1053,836)`** of `bluestar_set3_background.tga`, while their original destination patches (`(8,10)`, `(78,198)`, `(28,367)`, `(42,758)`, `(162,758)`) on `bluestar_set3_background.tga` are **clean background** (border residual ≤ 4–11 RGB units from compression noise).

Additionally, `Backdrop::drawCornerGradient()` (`src/backdrop.cpp`) renders the background as a single two-triangle quad split along the `TL → BR` diagonal rather than true bilinear interpolation, which introduces a subtle diagonal crease on tall `~9:20` portrait screens.

---

### B. Undersized Board (80.7% of Screen Width Instead of ~95%+)

Measured pixel bands in the `923×2000` screenshot:
- **Board + bezel width**: `x = 89..833` (`745px` / `923px` = **80.7%**, leaving **~90px dead margin on each side**).
- **Board interior**: `726px` (`~80.7px` per cell).

Why `makePortraitView()` (`src/game_view.cpp`) left ~180px of horizontal margin:
1. `SDLSurface.java` (`third_party/SDL/android-project/app/src/main/java/org/libsdl/app/SDLSurface.java`) computes `SDL_GetWindowSafeArea()` including `WindowInsets.Type.systemGestures()`, which on Android gesture navigation adds **~24–30dp (~70px)** on **both left and right edges** even in portrait.
2. `makePortraitView()` adds `padL = inL + 22*k` and `padR = inR + 22*k` to `bezelW` (`740*k`), expanding `cw` from `800*k` to `~922*k` and shrinking the entire canvas scale by ~15%.

Reclaiming those margins so the bezel spans **~97.5% of screen width** (`boardSide ≈ 95%`) increases cell width from `~80.7px` to **`~97.5px` (+21% linear, +46% tap area per cell)**.

---

### C. Dead Vertical Space (33.7%) & Inefficient HUD Layout

Measured vertical bands in the `923×2000` screenshot:
- `0.0% .. 14.6%` (`293px`): **Empty sky above header** (`rem * 0.35` pushed Row A down).
- `14.7% .. 19.9%` (`107px`): Row A — tiny `Arcade Lines` logo + floating `?` + flat dark-navy `Menu` rectangle.
- `22.1% .. 28.1%` (`118px`): Row B — `Score: 27` centered alone with wide empty wings on left & right.
- `30.0% .. 34.4%` (`89px`): Row C — `Next Balls:` + wide bar where **80% is empty** and preview balls are shrunk to ~`0.57×` cell size (because `makePortraitView()` always reserves width for `maxPreview = 8` even when spawning 2–3 balls).
- `36.4% .. 73.5%` (`744px`): Row D — 9×9 Board.
- `75.5% .. 80.9%` (`108px`): Row E — `Undo (5)`, `Sound`, `Music`, `New`.
- `80.9% .. 100.0%` (`381px`): **Empty sky below controls** (`rem * 0.65` stranded the thumb buttons 381px above the bottom).

Furthermore, `Menu`, `Undo (5)`, and `New` use flat sharp-cornered dark-navy rectangles (`UiDraw::drawModernButton`) that clash stylistically with the glossy 3D beveled Blue Star `Score` plate, `Next Balls` well, and `Sound`/`Music` circles.

---

## 2. Target Visual & Layout Design

### 1. Seamless Alpha Extraction & True Bilinear Backdrop
- **True Bilinear Backdrop**: Replace the 2-triangle quad in `Backdrop::drawCornerGradient()` (`src/backdrop.cpp`) with a subdivided `8×16` bilinear vertex grid so tall portrait gradients are smooth with zero diagonal banding. Ensure `gameCanvasRect_` covers the full frame (`0, 0, availW, availH`) in touch modes with zero 1px dark edges.
- **Alpha-Keyed HUD Atlas (`hudSheet_`) & Masked Borders (`src/assets.cpp`)**:
  - Keep `sheet_` intact inside the board area for `bezel`, `scorePlate`, and `previewPlate`, and apply analytical **rounded-rectangle SDF alpha masks** (`r = 4.5*sx` for bezel, `r = 13*sx` for plates) to strip only the 4 baked background corner triangles.
  - Extract `scorecaption0/2000`, `previewcaption0/2000`, `timecaption0/2000`, `soundbutton_enabled/disabled`, and `musicbutton_enabled/disabled` into a clean RGBA `hudSheet_` (`SpriteSheet::Hud`), keying out their baked background via:
    - Background-subtraction against clean `sheet` background (or robust border-fitted linear RGB plane) with smoothstep alpha ramp and foreground color decontamination (unpremultiplying edge anti-aliasing so no blue/grey halo remains).
    - Additional circular SDF outer clip (`r = 41.5 * sx`) on `soundbutton_*` and `musicbutton_*` for crisp circular rims.
  - Alpha-key `title0` / `title2000` in `title_` against `bg` at `(titleX, titleY)` (`bluestar_set3_background.tga[10:180, 8:295]`) using smooth alpha + color decontamination so silver lettering, drop shadow, and sparkles float cleanly over any background color.

### 2. Reclaiming Screen Width on Android (Larger Board)
- **Android Window Insets**: In `android/app/src/main/java/io/github/zmathias/arcadelines/ArcadeLinesActivity.java`, override `createSDLSurface(Context)` with a small subclass of `SDLSurface` that calls `super.onApplyWindowInsets(v, insets)` (preserving IME tracking) and on API 30+ reports `WindowInsets.Type.systemBars() | WindowInsets.Type.displayCutout() | WindowInsets.Type.tappableElement()` — excluding `systemGestures()` so portrait phones don't lose ~140px of width to left/right edge-swipe zones, while still protecting status bar, nav bar, and camera cutouts in both portrait and landscape.
- **Tighter Portrait Bezel Margins**: In `makePortraitView()` (`src/game_view.cpp`), tighten horizontal bezel padding to `8.0f * k` (`cw` baseline `bezelW + 16.0f * k = 756.0f * k`), expanding the board to **`~97.5%` bezel width / `~95%` playfield width**.

### 3. Redesigned Portrait Space Allocation & Ergonomics
```
┌──────────────────────────────────┐  ← Top Safe Area (inT + 8dp)
│ [Arcade Lines]      (?)   [Menu] │  ← Header (anchored near top)
├──────────────────────────────────┤
│   Score:            Next Balls:  │  ← Combined Status HUD (untimed)
│  [  27  ]      [ (●) (●) (●)   ] │    • Adaptive preview scale (~0.78× for ≤4 balls)
├──────────────────────────────────┤    • Timed mode: [Score] [Time] + compact Next row
│ ┌──────────────────────────────┐ │
│ │                              │ │
│ │                              │ │
│ │         9×9  BOARD           │ │  ← Centered in middle workspace
│ │       (~95% of width!)       │ │    (+21% wider, +46% cell area)
│ │                              │ │
│ │                              │ │
│ └──────────────────────────────┘ │
├──────────────────────────────────┤
│ [ Undo (5) ]  (🔊)  (🎵)  [ New ] │  ← Bottom Dock (ergonomic thumb zone,
└──────────────────────────────────┘    anchored comfortably above inB)
```

Key layout improvements in `src/game_view.cpp` & `src/board_renderer.cpp`:
- **Combined Untimed Status Row**: When `!timeBased`, place `Score` (~37% width) and `Next Balls` (~60% width) side-by-side in one compact row instead of two half-empty rows, saving ~110 units of vertical height. Place `comboPos` cleanly above/beside `scorePlate` with zero overlap.
- **Timed Mode**: Keep `Score` + `Time` side-by-side cleanly above a compact `Next Balls` strip.
- **Adaptive Preview Ball Scale**: Pass `previewCount` (active `game.preview().size()`, clamped to `[3, L.maxPreview]`) into `ViewInputs`. When `previewCount <= 4` (all standard levels), render preview balls larger (`~0.76–0.82×` cell size) and centered inside the well instead of shrinking for 8 balls; automatically scale down smoothly if Custom mode spawns 5–8 balls.
- **Vertical Anchoring**: Anchor the Header near `padT`, anchor the Bottom Dock cleanly near `canvasH - padB` (with a small bounded ergonomic lift `≤ 36*k` on ultra-tall phones so thumbs stay comfortable without leaving a 380px empty void), and center the HUD + Board together in the middle workspace.

### 4. Cohesive Blue Star Touch Button Styling
- Replace the flat dark-navy sharp rectangles on `Menu`, `Undo (5)`, and `New` with **9-sliced Blue Star beveled pill plates** (reusing the alpha-masked raised plate `(26, 266, 264, 83)` from `sheet_` with subtle brightness/tint modulation for primary `Menu`, pressed state, and disabled `Undo (0)` + crisp white shadowed text, falling back to `UiDraw::drawModernButton` when `!assets.hasOriginalArt()`).
- Ensure all 5 touch targets (`menuBtn`, `undoBtn`, `newBtn`, `soundBtn`, `musicBtn`) remain ≥ `48dp` across every device profile.

---

## 3. File-by-File Implementation Steps

1. **`android/app/src/main/java/io/github/zmathias/arcadelines/ArcadeLinesActivity.java`**
   - Override `createSDLSurface(Context)` with an `SDLSurface` subclass whose `onApplyWindowInsets` delegates to `super` and updates `SDLActivity.onNativeInsetsChanged` using `systemBars() | displayCutout() | tappableElement()` (omitting `systemGestures()`).
2. **`src/assets.h` & `src/assets.cpp`**
   - Add `SpriteSheet::Hud` and `Texture hudSheet_` (`hudTexture()`).
   - Add helper functions to:
     1. apply rounded-rect SDF alpha masking to `bezel`, `scorePlate`, and `previewPlate` on `sheet_`;
     2. extract and alpha-key `captions` + `sound/music` buttons into `hudSheet_` using background-subtraction / border-plane keying + circular SDF clip for audio buttons + color decontamination;
     3. alpha-key `title0` / `title2000` in `title_` against `bg` at `(titleX, titleY)`.
   - Route `SpriteSheet::Hud` in `textureFor(const Sprite&)` to `hudSheet_.tex`, and free `hudSheet_` in `destroySetVisuals()`.
3. **`src/backdrop.cpp`**
   - Replace the 2-triangle gradient in `drawCornerGradient()` with a subdivided bilinear quad grid (`8×16`).
   - Adjust `previewPlate` 9-slice border (`16 * sx`) so rounded corners never distort when scaled into a horizontal well.
4. **`src/game_view.h` & `src/game_view.cpp`**
   - Add `int previewCount = 3` (clamped `[1, L.maxPreview]`) to `ViewInputs`.
   - Rewrite `makePortraitView()` with:
     - `cw` baseline `bezelW + 16*k` (`~97.5%` bezel width);
     - Top-anchored Header row, Bottom-anchored Control dock, centered HUD + Board;
     - Combined Score + Next Balls row when `!timeBased` (and Score + Time / Next Balls when `timeBased`);
     - Adaptive `previewBallScale` based on `std::clamp(in.previewCount, 3, L.maxPreview)`.
5. **`src/board_renderer.cpp`**
   - Render `Undo`, `New`, and `Menu` using the 9-sliced Blue Star beveled plate with state tinting (primary/pressed/disabled) when `assets.hasOriginalArt()` is true, keeping `UiDraw::drawModernButton` as fallback.
   - Ensure `drawHud()` uses `assets.textureFor(s)` for captions and audio buttons so `SpriteSheet::Hud` is sampled cleanly.
6. **`src/app.cpp`**
   - Populate `vin.previewCount = std::max(1, int(game_.preview().size()))` in `updateFrameMetrics()`.
   - Update `App::layoutTest()` to verify the new portrait layout across all 8 device profiles (`untimed` + `timed`), plus add assertions checking that `phone-portrait` board bezel covers `>= 90%` of width and zero elements overlap.

---

## 4. Verification Plan

1. **Desktop Build & Automated Tests**:
   - Build the desktop target and run `--layout-test` and `--self-test` (`./build.sh -p linux -t`) to verify all 8 device profiles, `>= 48dp` touch sizes, safe-area bounds, and zero overlaps.
2. **Visual Verification in Phone Simulation**:
   - Run the desktop binary with `--form-factor phone` and portrait window sizes (e.g., `412×915` / `540×1200`) in both untimed and timed modes, plus `--insets 0,96,0,64`, confirming:
     - Zero rectangular borders around `Arcade Lines` logo, `Score:`, `Next Balls:`, `Sound`, `Music`, plates, or board bezel.
     - Smooth gradient with seamless match behind every HUD graphic.
     - Board fills ~95% of screen width, preview balls are large and centered, and top/bottom anchors eliminate dead space.
     - `Menu`, `Undo`, and `New` buttons match the Blue Star beveled aesthetic in normal, pressed, and disabled states.
3. **Android APK Build**:
   - Run `./build.sh -p android` (or `./android/gradlew assembleDebug`) to verify `ArcadeLinesActivity.java` and native C++ sources compile cleanly for `arm64-v8a`.
