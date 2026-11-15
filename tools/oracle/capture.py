#!/usr/bin/env python3
"""Capture and inspect the original game or a port screenshot.

Examples:
  python3 capture.py --shot /tmp/oracle.png --out /tmp/content.png --json
  python3 capture.py --port /tmp/port_game.png --json

The original screenshot is a full Xvfb root capture; the game canvas is the
largest non-black rectangle below the window menu bar.  The port screenshot is
already the native skin size.

Board detection uses the original set-3 ball atlas.  It is intentionally a
small, dependency-light classifier: enough to drive the input bot and to count
preview balls, not a replacement for exact sprite comparison.
"""
from __future__ import annotations

import argparse
import json
import os
import subprocess
import sys
from pathlib import Path

import numpy as np
from PIL import Image

# Explicit atlas cells for the set3 80x80 ball sheet.  The first three rows
# are the pieces the port already detected; the last rows add the propeller,
# hourglass, and magnet so a patched oracle level can be recognised.
SPRITE_CELLS = [
    ("yellow", 0, 0), ("white", 1, 0), ("twocolorredorange", 2, 0),
    ("twocolorgreenyellow", 3, 0), ("twocolorbluewhite", 4, 0), ("green", 5, 0),
    ("red", 0, 1), ("purple", 1, 1), ("orange", 2, 1), ("lblue", 3, 1),
    ("joker", 4, 1), ("black", 5, 1),
    ("3x", 0, 2), ("6x", 1, 2), ("9x", 2, 2), ("dynamite", 3, 2),
    ("eimer", 4, 2), ("blue", 5, 2),
    ("hourglass", 3, 5), ("propeller0", 4, 5), ("propeller1", 5, 5),
    ("propeller2", 0, 6), ("propeller3", 1, 6), ("propeller4", 2, 6),
    ("magnet", 3, 6),
]
COLORS = {"yellow", "white", "red", "green", "orange", "blue", "purple", "lblue", "black"}
WILD = {"joker", "3x", "6x", "9x", "dynamite", "eimer", "hourglass", "magnet",
        "propeller0", "propeller1", "propeller2", "propeller3", "propeller4"}
TWO = {
    "twocolorredorange": {"red", "orange"},
    "twocolorgreenyellow": {"green", "yellow"},
    "twocolorbluewhite": {"blue", "white"},
}


def repo_root() -> Path:
    return Path(__file__).resolve().parents[2]


def default_atlas() -> Path:
    return repo_root() / "assets" / "original" / "resources" / "bluestar_set3_balls.tga"


def load_sprites(atlas: Path):
    sheet = np.array(Image.open(atlas).convert("RGBA")).astype(np.int16)
    out = []
    for name, col, row in SPRITE_CELLS:
        x, y = col * 80, row * 80
        s = sheet[y:y + 80, x:x + 80]
        out.append((name, s[:, :, :3], s[:, :, 3] > 128))
    return out


def screenshot(path: Path, display: str) -> None:
    env = dict(os.environ)
    subprocess.run(
        ["import", "-display", display, "-window", "root", f"png:{path}"],
        check=True, env=env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
    )


def content_bbox(im: np.ndarray) -> tuple[int, int, int, int]:
    """Largest non-black rectangle below the title/menu area."""
    mask = im.sum(axis=2) > 30
    rows = mask[60:].sum(axis=1)
    cols = mask.sum(axis=0)
    ys = np.where(rows > 100)[0] + 60
    xs = np.where(cols > 100)[0]
    if len(xs) == 0 or len(ys) == 0:
        raise SystemExit("no game content found")
    return int(xs.min()), int(ys.min()), int(xs.max()) + 1, int(ys.max()) + 1


def detect_board(im: np.ndarray, sprites, threshold: float = 55.0):
    grid = [[None] * 9 for _ in range(9)]
    for r in range(9):
        for c in range(9):
            x, y = 333 + 80 * c, 116 + 80 * r
            patch = im[y:y + 80, x:x + 80]
            best = (1e9, "empty")
            for name, sprite, alpha in sprites:
                v = float(np.abs(patch[alpha] - sprite[alpha]).mean())
                if v < best[0]:
                    best = (v, name)
            if best[0] < threshold:
                grid[r][c] = best[1]
    return grid


def count_preview(im: np.ndarray) -> int:
    """Count balls in the set-3 preview column.

    The preview panel is a flat blue-grey (147,160,176) at the ball centre line,
    so every ball, including the grey fan, differs from that background.  Row
    bands closer than 25px are merged because the fan's blades and hub produce
    two bands but are one ball.
    """
    region = im[150:860, 1130:1205]
    background = np.array([147, 160, 176])
    mask = np.abs(region - background).max(axis=2) > 30
    rows = mask.sum(axis=1)
    bands = []
    in_band = False
    for i, v in enumerate(rows):
        if v > 15 and not in_band:
            start, in_band = i, True
        elif v <= 15 and in_band:
            if i - start > 15:
                bands.append((start + 150, i + 150))
            in_band = False
    if in_band and 860 - (start + 150) > 15:
        bands.append((start + 150, 860))
    # Drop the bottom frame/border band.
    bands = [b for b in bands if not (b[1] >= 855 and b[0] > 820)]
    merged = []
    for b in bands:
        if merged and b[0] - merged[-1][1] < 25:
            merged[-1] = (merged[-1][0], b[1])
        else:
            merged.append(b)
    return len(merged)


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--shot", type=Path, help="capture the Xvfb root to this file")
    ap.add_argument("--port", type=Path, help="inspect an existing port screenshot")
    ap.add_argument("--out", type=Path, help="write the cropped canvas here")
    ap.add_argument("--atlas", type=Path, default=default_atlas())
    ap.add_argument("--display", default=os.environ.get("DISPLAY", ":99"))
    ap.add_argument("--json", action="store_true")
    args = ap.parse_args()

    if args.shot:
        screenshot(args.shot, args.display)
        src = args.shot
        full = np.array(Image.open(src).convert("RGB")).astype(np.int16)
        x0, y0, x1, y1 = content_bbox(full)
        im = full[y0:y1, x0:x1]
    elif args.port:
        im = np.array(Image.open(args.port).convert("RGB")).astype(np.int16)
        x0 = y0 = 0
        x1, y1 = im.shape[1], im.shape[0]
    else:
        ap.error("one of --shot or --port is required")

    sprites = load_sprites(args.atlas)
    grid = detect_board(im, sprites)
    balls = [
        {"row": r, "col": c, "kind": grid[r][c]}
        for r in range(9) for c in range(9) if grid[r][c]
    ]
    result = {
        "size": [int(im.shape[1]), int(im.shape[0])],
        "offset": [int(x0), int(y0)],
        "balls": balls,
        "ball_count": len(balls),
        "preview_count": count_preview(im),
        "counts": {k: sum(1 for b in balls if b["kind"] == k) for k in sorted({b["kind"] for b in balls})},
    }
    if args.out:
        Image.fromarray(im.astype(np.uint8)).save(args.out)
    if args.json:
        print(json.dumps(result, indent=2))
    else:
        print(f"{result['size'][0]}x{result['size'][1]} offset={result['offset']} "
              f"balls={result['ball_count']} preview={result['preview_count']}")
        for b in balls:
            print(f"  ({b['row']},{b['col']}) {b['kind']}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
