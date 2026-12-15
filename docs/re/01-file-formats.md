# 01 - File formats and asset pipeline

The original install is a mix of custom binary formats, ordinary images, OGG
audio, and Windows resources. The port keeps the original files in the
git-ignored `assets/original/` tree and reads them at runtime; no original
asset is committed.

## Directory layout

```text
Arcade Lines.exe
fpl/
  reslev0.fpl … reslev7.fpl
  newreglightreslev.fpt
  oldreglightreslev.fpt
resources/
  Blue Star_Set1.als / .tga
  Blue Star_Set2.als / .tga
  Blue Star_Set3.als / .tga
sound/
  Cosmic.XM
  combo.ogg  error.ogg  explode.ogg  fan.ogg  hourglass.ogg
  plop.ogg   plop_away.ogg  splash.ogg  timeout.ogg
hints/
  bucket.bmp dynamite.bmp fan.bmp hourglass.bmp joker.bmp
  multi.bmp twocolor.bmp combo.jpg nopath.jpg questionsign.jpg
languages.rc
arcade-lines-loc-en.chm / -de.chm / -it.chm
```

## `.fpl` level files

A `.fpl` file is an encrypted XML document. The plaintext begins with an
`<fpl>`-style root and contains one level object. The reader in
`src/blowfish.cpp` reproduces the original pipeline:

1. Strip the `enc10` prefix.
2. Decode the custom base64 alphabet.
3. Decrypt the bytes with Blowfish in ECB mode.
4. Parse the resulting XML.

The Blowfish key is the ASCII string:

```text
fAHva25Azeq977Za1H25iZaNW26yYzN2
```

The decrypted files are cached locally as `assets/original/fpl_dec/*.xml`.
The loader falls back to runtime decryption of the raw `fpl/*.fpl` files,
which is what the shipped build uses.

### Level fields

The XML attributes map onto the level object at these offsets. The port uses
the same names in `src/level.cpp`.

| Offset | XML attribute | Meaning |
| --- | --- | --- |
| `0x130` | `startundo` | Starting undo count |
| `0x134` | `startnewballspermove` | Balls dropped after a normal move |
| `0x138` | `increasenmoves` | Moves between “one more ball” steps |
| `0x13c` | `minimumrowsize` | Minimum row length (normally 5) |
| `0x140` | `istimebased` | Time mode flag |
| `0x144` | `starttimeleft` | Starting seconds |
| `0x148` | `startballs` | Pieces on the initial board |
| `0x14c` | `startnextsteps…` | First steps-to-increase counter |
| `0x150` | `startsteps…` | Second steps-to-increase counter |
| `0x154` | - | Ball-factory probability map handle |
| `0x158` | - | Current undo count |
| `0x15c` | - | Current balls-per-move |
| `0x160` | - | Steps until the next increase |
| `0x164` | - | Next steps value |
| `0x168` | - | Balls to drop on the next move |
| `0x16c` | - | Current time left |
| `0x170` | `handle` | Level number |

### Factory probabilities

| Offset | XML attribute | Default |
| --- | --- | --- |
| `0x178` | `jokerprob` | 2 |
| `0x17c` | `twocolorprob` | 2 |
| `0x180` | `regballcolors` | 7 |
| `0x184` | `bucketprob` | 1 |
| `0x188` | `dynamiteprob` | 1 |
| `0x18c` | `multiplicatorprob` | 1 |
| `0x190` | `propellerprob` | 1 |
| `0x194` | `hourglassprob` | 0 |

The shipped values are:

| Level | colours | joker | two-colour | bucket | dynamite | mult | fan | hourglass |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 0 Kids | 6 | 6 | 6 | 3 | 0 | 0 | 0 | 0 |
| 1 Easy | 7 | 4 | 6 | 2 | 6 | 3 | 2 | 0 |
| 2 Regular | 7 | 7 | 4 | 2 | 2 | 2 | 1 | 0 |
| 3 Difficult | 8 | 3 | 2 | 1 | 1 | 1 | 4 | 0 |
| 4 Pro | 9 | 1 | 1 | 1 | 1 | 1 | 6 | 0 |
| 5 Regular Light | 7 | 12 | 4 | 0 | 3 | 0 | 0 | 0 |
| 6 Custom | 6 | 4 | 6 | 1 | 4 | 1 | 3 | 0 |
| 7 Time Based | 7 | 4 | 4 | 2 | 2 | 2 | 2 | 10 |

## `.fpt` trial templates

`newreglightreslev.fpt` and `oldreglightreslev.fpt` are copies of the
Regular Light level used by the trial installer. The game copies one over
`reslev5.fpl` depending on the registration state. They are otherwise the
same format as `.fpl`.

## `.als` graphics sets

An `.als` file is a small INI-like layout sheet. It names the image files and
defines the board geometry and sprite rectangles. The port parses it in
`src/assets.cpp`.

Known layouts:

| Set | Background | Board origin | Cell | Notes |
| --- | --- | --- | --- | --- |
| 1 | `bluestar_set1_background` 578×404 | `(153, 53)` | 36 | Original small layout |
| 2 | `bluestar_set2_*` | - | - | Alternate skin |
| 3 | `bluestar_set3_background` 1273×890 | `(333, 116)` | 80 | Large “deluxe” skin |

The `.tga` files are **not** real TGA files. They are JPEG data with a `.tga`
extension; the loader detects the JPEG magic and decodes them with
`stb_image`. The ball atlas is a 6×7 grid of cells; the layout sheet names
each cell (`set1_black`, `set1_joker`, `set1_propeller0`, …).

The layout sheet itself is the full UI: score panel, “Next Balls” column,
buttons, and labels. The port draws the sheet and covers the central board
with the empty-cell sprite, which reproduces the original composition without
needing to cut every panel.

## `languages.rc`

`languages.rc` starts with `mode=enc` and contains base64-looking blobs. It is
the localized string table for the VCL forms. It has not been fully decoded;
the English strings used by the port come from the Flash/web build’s
`gameText_string` table, which matches the Windows text for the shared
messages (joker, two-colour, dynamite, combo, invalid move, tutorial).

## CHM help

`arcade-lines-loc-*.chm` are compiled HTML help files. They contain the
illustrated manual. The Windows binary does not embed this text; it launches
the CHM. The port does not depend on it, but it is the best source for the
original wording of the special-piece descriptions.

## Audio

| File | Event |
| --- | --- |
| `plop.ogg` | Ball placed / new balls appear |
| `plop_away.ogg` | Ball dissolved |
| `combo.ogg` | Combo counter ≥ 2 |
| `explode.ogg` | Dynamite |
| `fan.ogg` | Propeller |
| `hourglass.ogg` | Hourglass |
| `splash.ogg` | Paint bucket |
| `error.ogg` | Invalid move |
| `timeout.ogg` | Time expired |
| `Cosmic.XM` | Background music (libopenmpt) |

The original uses BASS for playback. The port uses a small SDL audio mixer
with libvorbis for OGG and libopenmpt for the XM module.

## Why the assets stay out of git

The original art, levels, and audio are copyrighted. The repository commits
only the loader, the fallback geometry, and the open-source Noto Sans font
(with its OFL license). A user who owns the game can point the port at their
install; the runtime then uses the original files.
