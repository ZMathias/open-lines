# 06 - UI composition and audio

## Logical layout

The original draws a fixed 578×404 canvas for the small skin, 913×638 for the
middle skin, and 1273×890 for the large skin. The port parses all three
`Blue Star_SetN.als` files, picks the largest set that fits the display and
has all of its assets, and renders gameplay into an offscreen native-size
target. That target is then presented with integer scaling and
nearest-neighbour filtering, so set 3 is pixel-exact at 1273×890 and the
smaller skins never resample their balls or HUD every frame.

The small skin (`Blue Star_Set1.als`):

| Element | Position / size |
| --- | --- |
| Canvas | 578×404 |
| Board origin | `(153, 53)` |
| Cell | 36×36 |
| Board | 9×9 cells, 324×324 |
| Score panel | left of the board |
| Preview column | right of the board |

The large skin (`Blue Star_Set3.als`):

| Element | Position / size |
| --- | --- |
| Canvas | 1273×890 |
| Board origin | `(333, 116)` |
| Cell | 80×80 |

The layout sheet is a single set-3 image containing the panels, labels,
buttons, and the pieces of the smaller layouts. The original does not draw it
as one flat background. The `.als` file defines:

- `set1_background.jpg` / `set2_background.jpg` - the set-3 sheet scaled
  once by 454/1000 or 717/1000;
- `setN_scorecaption0` / `setN_scorecaption2000` - cropped “Score:” labels;
- `setN_previewcaption0` / `setN_previewcaption2000` - cropped “Next Balls:”;
- `setN_timecaption0` / `setN_timecaption2000` - cropped “Time left:”;
- `setN_scorex/y`, `setN_timex/y`, `setN_previewx/y` - number/ball positions;
- `setN_scorecaption0x/y`, etc. - caption positions.

The port parses those crops and positions, draws set 3 at 1:1, and scales the
set-1/set-2 crops by the same factor as their background. This is why the HUD
uses the original lettering rather than a modern font. The `2000` variants
belong to the separate 2000 edition, not to a score threshold, so version
1.81 uses the `0` variants.

## Bitmap font

The original HUD uses the bitmap font in the `.als` set
(`bluestar_fonts.tga` / `set3_A_fonts.tga`). The port parses the font glyph
rectangles and draws score, time, and counters with `drawBitmapText`. The
glyph rectangles are skin-specific: 50px high for set 3, 35px for set 2, and
20px for set 1. Modern menus use Noto Sans (OFL) for readability and
localization.

## Screens

The port reproduces the following screens:

- main menu (`TMainForm`: 650×490 black client area, 400×240 splash, menu bar),
- gameplay,
- pause overlay,
- port settings,
- highscores,
- game statistics,
- help / strategy hints / detailed rules / about,
- game over.

The main menu is no longer a dark panel with large buttons. It uses the
original splash art and a custom menu bar transcribed from the embedded
`TMainForm` DFM: `Game`, `Game Difficulty`, `Graphics Settings`,
`Sound Volume`, and `Help`. Difficulty is selected from the
`Game Difficulty` submenu, so there is no separate mode-selection screen.
Promotional, trial, registration, and “buy now” items are omitted because the
port is DRM-free. Port-only options live in `Graphics Settings > Port
Settings...`.

## HUD

| Field | Source |
| --- | --- |
| Score | `TFivepStatistics + 0x1dc` |
| Time | `TFivepLevel + 0x16c` |
| Next balls | `TFivepLevel + 0x168` |
| Undo count | `TFivepLevel + 0x158` |
| Combo | `TFivepStatistics + 0x1e4` |
| Preview | `TPreviewBallBuffer` |

The score is **not** zero-padded in the original (a verified clear showed
`5`, not `000005`).  The digits are blue with a white outline.  The port now
uses `%d` plus `drawBitmapTextOutlined()`; the timer still uses `%d:%02d`.

## Selection and path styling

- Selected piece: warm yellow tint.
- Hovered empty cell: faint blue tint.
- Reachable path: light-blue line with a brighter core, dots on intermediate
  cells, and a ring on the destination.
- Unreachable hover: red tint.

The original uses a separate “Select” movie clip with `_alpha = 40` and
switches empty cells to a `highlight` frame. The port's vector overlay is a
modern rendering of the same idea.

## Audio events

The original uses BASS. The event mapping recovered from the binary is:

| Sound | Trigger | Address |
| --- | --- | --- |
| `plop.ogg` | New balls dropped | `0x004aa360` (`TFivepGame__InjectBalls`) |
| `plop_away.ogg` | Ball dissolved (when batch has no dynamite) | `0x004a2a7c` (`TFivepGame__ResolveDissolveAndScore`) |
| `combo.ogg` | Combo counter ≥ 2 (in addition to `plop_away`/`explode`) | `0x004a2a7c` (`TFivepGame__ResolveDissolveAndScore`) |
| `explode.ogg` | Dynamite dissolved (instead of `plop_away.ogg`) | `0x004a2a7c` (`TFivepGame__ResolveDissolveAndScore`) |
| `fan.ogg` | Propeller blows a ball | `0x00419f90` (`TPropellerJoker__ProcessAction`) |
| `hourglass.ogg` | Hourglass dissolved | `0x00419e44` (`THourGlassJoker__Dissolve`) |
| `splash.ogg` | Paint bucket dissolved | `0x004188f0` (`TPaintBucketJoker__Dissolve`) |
| `error.ogg` | Invalid move | `0x0049e2d0` (`TFivepGame__DragMove`), `0x0049e754` (`TFivepGame__ClickMove`) |
| `timeout.ogg` | Countdown tick each second while `timeLeft < 11` | `0x004a1238` (`TFivepGame__OnTimerTick`) |

`TFivepGame__ResolveDissolveAndScore` (`0x004a2a7c`) checks
`TFivepStatisticsContainer__HasDynamite` (`0x004c3570`) so `explode.ogg` and
`plop_away.ogg` are **mutually exclusive per clear pass**; when `combo > 1` it
additionally plays `combo.ogg` (and offers hint `0x1a` at `combo == 2`). It
also creates the floating score popup showing `(deltaScore / combo)`, plus
`"x<combo>"` appended when `combo > 1` (drawn with `combofont`), and triggers
`TPersonalLetter` when `score >= 600` (`TFivepGame__GetIntSetting(0x10)`).

`TFivepGame__OnTimerTick` (`0x004a1238`) runs at 1 Hz: in time mode it plays
`timeout.ogg` on every tick while `timeLeft < 11` (`10..1` seconds remaining),
and when idle (no ball selected and board non-empty) at `rand() % 3 == 0` it
picks a random occupied ball via `0x005182f8` and, if `IsColored()` (`+0x38`),
triggers a `particle` glint (`ballsfx1offsetx/y`).

`TFivepStatistics__PopulateStatisticsForm` (`0x004eafc8`) populates the
`TFivepStatisticsForm` labels and `TChart` series, formatting combo chart X
labels as `"<n> x"` (`0x0069f4d5` `" x"`). `TFivepStatistics__EndMove`
(`0x004c0340`) records `comboHist[combo]` only when a non-clearing move ends a
`combo > 1` streak (`comboClearedThisMove == 0 && 1 < combo`).

Measured source peaks are `plop` 0.299, `plop_away` 0.295, `combo` 0.573,
`explode` 0.631, `fan` 0.740, `hourglass` 0.820, `splash` 0.793, `error`
0.286, and `timeout` 0.631.  The plop effects are intrinsically about half as
loud as the others, so the port plays both at gain 0.85 instead of the old
0.20/0.56 attenuation.  Audible balance still needs a playtest pass.

## Music

`Cosmic.XM` is a FastTracker II module. The original plays it through BASS.
The port plays it through libopenmpt and mixes it with the OGG effects in a
small SDL audio callback.

## Settings

The original stores sound/music toggles and the selected skin in the registry
or an INI file next to the executable. The port stores the same settings in a
small text file next to the binary (or in the user config directory on
Linux).

## Still approximate

- The original menu bar is drawn by Windows. The port matches the captions,
  grouping, and layout with a custom menu bar and Noto Sans; the native font
  rendering is not pixel-identical.
- The original font atlas uses a different glyph order per skin; the port
  reads the `.als` rectangles, so it follows the skin.
- `Autosave Game` and `Show Hints During Game` are present and toggle their
  saved flags, but autosave/hint gameplay is not fully implemented.
- `Adjust Custom Level` is present but does not yet open the custom-level
  editor.
- The original's exact button hover states are not fully reproduced.
