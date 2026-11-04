# 06 — UI composition and audio

## Logical layout

The original draws a fixed 578×404 canvas for the small skin and a 1273×890
canvas for the large skin. The port uses the same logical coordinates and
scales to the window, so the HUD keeps the original proportions.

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

The layout sheet is a single image containing the panels, labels, and
buttons. The original does not draw it as one flat background. The `.als`
file defines:

- `set1_background.jpg` — the set-3 sheet scaled to 578×404;
- `set1_scorecaption0` / `set1_scorecaption2000` — cropped “Score:” labels;
- `set1_previewcaption0` / `set1_previewcaption2000` — cropped “Next Balls:”;
- `set1_timecaption0` / `set1_timecaption2000` — cropped “Time left:”;
- `set1_scorex/y`, `set1_timex/y`, `set1_previewx/y` — number/ball positions;
- `set1_scorecaption0x/y`, etc. — caption positions.

The port parses those crops and positions and draws the caption sprites over
the scaled sheet, which is why the HUD now uses the original lettering rather
than a modern font. The `2000` variants are used once the value reaches 2000.

## Bitmap font

The original HUD uses the bitmap font in the `.als` set
(`bluestar_fonts.tga` / `set3_A_fonts.tga`). The port parses the font glyph
rectangles and draws score, time, and counters with `drawBitmapText`. Modern
menus use Noto Sans (OFL) for readability and localization.

## Screens

The port reproduces the following screens:

- main menu,
- mode selection,
- gameplay,
- pause overlay,
- settings,
- highscores,
- help / how to play,
- game over.

The menu captions and mode names come from the English resources. The
original menu is a VCL form; the DFM resources are embedded in the executable
and have not been fully extracted. The port's layout is therefore a faithful
reconstruction, not a pixel-exact copy of the VCL form.

## HUD

| Field | Source |
| --- | --- |
| Score | `TFivepStatistics + 0x1dc` |
| Time | `TFivepLevel + 0x16c` |
| Next balls | `TFivepLevel + 0x168` |
| Undo count | `TFivepLevel + 0x158` |
| Combo | `TFivepStatistics + 0x1e4` |
| Preview | `TPreviewBallBuffer` |

The score is drawn with leading zeros in the original bitmap font. The port
uses `%06d` for the score and `%d:%02d` for the timer.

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
| `plop.ogg` | New balls dropped | `0x004aa360` |
| `plop_away.ogg` | Ball dissolved | `0x004a2a7c` |
| `combo.ogg` | Combo counter ≥ 2 | `0x004a2a7c` |
| `explode.ogg` | Dynamite | `0x004a2a7c` |
| `fan.ogg` | Propeller | `0x00419f90` |
| `hourglass.ogg` | Hourglass | `0x00419e44` |
| `splash.ogg` | Paint bucket | `0x004188f0` |
| `error.ogg` | Invalid move | `0x0049e2d6` |
| `timeout.ogg` | Time expired | `0x004a1238` |

The port maps the same events to the same files. `TFivepGame__ShowScore`
(`0x004a2a7c`) is also where the combo sound is chosen: it plays `combo.ogg`
when the combo counter is greater than 1.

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

- The exact VCL form geometry and menu captions are reconstructed, not
  extracted.
- The original font atlas uses a different glyph order per skin; the port
  reads the `.als` rectangles, so it follows the skin.
- The “Next Balls: N” label sits slightly close to the preview column in the
  small skin. This is a layout polish item, not a logic bug.
- The original's title sprite alpha and the exact button hover states are not
  fully reproduced.
