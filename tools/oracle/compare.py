#!/usr/bin/env python3
"""Pixel-compare an original oracle screenshot with a port screenshot.

The original screenshot is cropped to its game canvas automatically.  The port
screenshot must already be the native skin size.

Example:
  python3 compare.py --orig /tmp/shot_clean.png --port /tmp/port_game.png
"""
from __future__ import annotations

import argparse
import json
from pathlib import Path

import numpy as np
from PIL import Image

from capture import content_bbox


def load_original(path: Path) -> np.ndarray:
    im = np.array(Image.open(path).convert("RGB")).astype(np.int16)
    x0, y0, x1, y1 = content_bbox(im)
    return im[y0:y1, x0:x1]


def best_shift(orig: np.ndarray, port: np.ndarray, radius: int = 3):
    h, w = port.shape[:2]
    best = (1e9, (0, 0))
    for dy in range(-radius, radius + 1):
        for dx in range(-radius, radius + 1):
            x0, y0 = dx, dy
            if x0 < 0 or y0 < 0 or x0 + w > orig.shape[1] or y0 + h > orig.shape[0]:
                continue
            d = float(np.abs(orig[y0:y0 + h, x0:x0 + w] - port).mean())
            if d < best[0]:
                best = (d, (dx, dy))
    return best


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--orig", type=Path, required=True)
    ap.add_argument("--port", type=Path, required=True)
    ap.add_argument("--diff", type=Path, help="write a difference heatmap")
    ap.add_argument("--json", action="store_true")
    args = ap.parse_args()

    orig = load_original(args.orig)
    port = np.array(Image.open(args.port).convert("RGB")).astype(np.int16)
    if orig.shape[:2] != port.shape[:2]:
        raise SystemExit(f"size mismatch: original {orig.shape[1]}x{orig.shape[0]} "
                         f"vs port {port.shape[1]}x{port.shape[0]}")
    score, (dx, dy) = best_shift(orig, port)
    a = orig[dy:dy + port.shape[0], dx:dx + port.shape[1]] if dy >= 0 and dx >= 0 else orig
    # For negative shifts just fall back to zero shift; the reported score still
    # tells the caller whether the layouts line up.
    if a.shape != port.shape:
        a = orig[:port.shape[0], :port.shape[1]]
        dx = dy = 0
    d = np.abs(a - port).mean(axis=2)

    regions = {
        "left_static": (0, 0, 320, 890),
        "board": (324, 105, 1063, 845),
        "preview_column": (1063, 0, 1273, 890),
        "title": (0, 0, 320, 180),
        "score_number": (70, 250, 310, 360),
        "buttons": (0, 700, 320, 890),
    }
    out = {
        "best_shift": [int(dx), int(dy)],
        "global_mean_abs_diff": round(float(d.mean()), 4),
        "pct_pixels_over_10": round(float((d > 10).mean() * 100), 3),
        "regions": {},
    }
    for name, (x0, y0, x1, y1) in regions.items():
        s = d[y0:y1, x0:x1]
        out["regions"][name] = {
            "mean_abs_diff": round(float(s.mean()), 4),
            "pct_over_10": round(float((s > 10).mean() * 100), 3),
        }
    if args.diff:
        heat = np.clip(d * 4, 0, 255).astype(np.uint8)
        Image.fromarray(heat).save(args.diff)
    print(json.dumps(out, indent=2) if args.json else out)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
