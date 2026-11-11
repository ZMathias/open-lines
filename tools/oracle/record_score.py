#!/usr/bin/env python3
"""Record the move that changes the score in the live 1.81 oracle.

This is a pragmatic variant of the planner that produced the first verified
score.  It captures a short XWD burst around every candidate move and keeps the
burst whose move changes the score box.  That avoids having to predict exactly
which placement will clear a line.

Start a fresh game first (the evaluation build allows one game per process).
"""
from __future__ import annotations

import argparse
import json
import os
import shutil
import subprocess
import sys
import threading
import time
from collections import Counter, deque
from pathlib import Path

import numpy as np
from PIL import Image

sys.path.insert(0, str(Path(__file__).resolve().parent))
from capture import COLORS, TWO, WILD, detect_board, load_sprites
import record_animation as ra

ORIGIN = ra.ORIGIN
CELL = 80
BOARD = (333, 116)


def shot_canvas(e):
    p = Path("/tmp/port_probe.xwd")
    subprocess.run(["xwd", "-root", "-silent", "-out", str(p)],
                   env=e, check=True, stdout=subprocess.DEVNULL,
                   stderr=subprocess.DEVNULL)
    full = ra.read_xwd(p)
    x, y = ORIGIN
    return full[y:y + 890, x:x + 1273]


def fits(v, target):
    if v is None:
        return False
    if v == target or v in WILD:
        return True
    return v in TWO and target in TWO[v]


def cell_center(r, c):
    return (ORIGIN[0] + BOARD[0] + c * CELL + CELL // 2,
            ORIGIN[1] + BOARD[1] + r * CELL + CELL // 2)


def path_to(grid, src, dst):
    if grid[dst[0]][dst[1]] is not None:
        return None
    q = deque([src])
    prev = {src: None}
    while q:
        r, c = q.popleft()
        if (r, c) == dst:
            out = []
            cur = dst
            while cur is not None:
                out.append(cur)
                cur = prev[cur]
            return out[::-1]
        for dr, dc in ((1, 0), (-1, 0), (0, 1), (0, -1)):
            nr, nc = r + dr, c + dc
            if 0 <= nr < 9 and 0 <= nc < 9 and (nr, nc) not in prev and grid[nr][nc] is None:
                prev[(nr, nc)] = (r, c)
                q.append((nr, nc))
    return None


def nearest_empty(grid, src, avoid_row=None):
    best = None
    for r in range(9):
        for c in range(9):
            if grid[r][c] is not None or (avoid_row is not None and r == avoid_row):
                continue
            p = path_to(grid, src, (r, c))
            if p and (best is None or len(p) < len(best[1])):
                best = ((r, c), p)
    return best[0] if best else None


def drag(src, dst, e):
    x1, y1 = cell_center(*src)
    x2, y2 = cell_center(*dst)
    subprocess.run(["xdotool", "mousemove", str(x1), str(y1), "mousedown", "1"], env=e)
    time.sleep(0.12)
    subprocess.run(["xdotool", "mousemove", str(x2), str(y2)], env=e)
    time.sleep(0.12)
    subprocess.run(["xdotool", "mouseup", "1"], env=e)


def score_sig(im):
    return im[250:360, 70:310].astype(np.int16)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--out", type=Path, default=Path("/tmp/arcade-score"))
    ap.add_argument("--seconds", type=float, default=1.8)
    ap.add_argument("--origin", default="163,177",
                    help="canvas origin in the root screenshot (port: 0,0)")
    ap.add_argument("--atlas", type=Path,
                    default=Path(__file__).resolve().parents[2] / "assets" / "original" /
                            "resources" / "bluestar_set3_balls.tga")
    args = ap.parse_args()
    global ORIGIN
    ORIGIN = tuple(int(v) for v in args.origin.split(","))
    e = ra.env()
    sprites = load_sprites(args.atlas)

    im = shot_canvas(e)
    base_score = score_sig(im)
    grid = detect_board(im, sprites)
    cand = sorted(((sum(1 for row in grid for v in row if fits(v, col)), col)
                   for col in COLORS), reverse=True)
    target = cand[0][1]
    print("start", Counter(v for row in grid for v in row if v), "target", target, cand[:4],
          flush=True)

    # Filler until the target has at least five candidates.
    for _ in range(8):
        if sum(1 for row in grid for v in row if fits(v, target)) >= 5:
            break
        balls = [(r, c) for r in range(9) for c in range(9) if grid[r][c]]
        if not balls:
            print("no balls", flush=True)
            return 1
        b = max(balls, key=lambda x: abs(x[0] - 4) + abs(x[1] - 4))
        tgt = nearest_empty(grid, b)
        if not tgt:
            break
        drag(b, tgt, e)
        time.sleep(1.5)
        im = shot_canvas(e)
        grid = detect_board(im, sprites)
        print("filler", b, tgt, Counter(v for row in grid for v in row if v), flush=True)

    # Lock the best row window.
    best = None
    for r in range(9):
        for st in range(5):
            cols = list(range(st, st + 5))
            sc = (2 * sum(1 for c in cols if fits(grid[r][c], target))
                  + sum(1 for c in cols if grid[r][c] is None)
                  - 4 * sum(1 for c in cols if grid[r][c] is not None and not fits(grid[r][c], target)))
            if best is None or sc > best[0]:
                best = (sc, r, cols)
    _, row, cols = best
    print("locked row", row, "cols", cols, flush=True)

    args.out.mkdir(parents=True, exist_ok=True)
    for step in range(40):
        im = shot_canvas(e)
        grid = detect_board(im, sprites)
        slots = [c for c in cols if not fits(grid[row][c], target)]
        if not slots:
            print("row complete but score unchanged; waiting", flush=True)
            time.sleep(1.0)
            continue
        c = slots[0]
        dst = (row, c)
        move = None
        if grid[row][c] is not None:
            tgt = nearest_empty(grid, (row, c), avoid_row=row)
            if tgt:
                move = ((row, c), tgt, "evict")
        else:
            balls = [(r, cc) for r in range(9) for cc in range(9)
                     if r != row and grid[r][cc] is not None and fits(grid[r][cc], target)]
            balls.sort(key=lambda b: abs(b[1] - c) + abs(b[0] - row))
            for b in balls:
                if path_to(grid, b, dst):
                    move = (b, dst, "place")
                    break
        if move is None:
            balls = [(r, cc) for r in range(9) for cc in range(9) if grid[r][cc]]
            if not balls:
                print("no balls left", flush=True)
                break
            b = max(balls, key=lambda x: abs(x[0] - row))
            tgt = nearest_empty(grid, b)
            if not tgt:
                print("stuck", flush=True)
                break
            move = (b, tgt, "filler")

        src, dst, kind = move
        print(f"step {step}: {kind} {src}->{dst} slot={c}", flush=True)
        cap = ra.Capture(args.out, e)
        cap.start()
        time.sleep(0.12)
        drag(src, dst, e)
        time.sleep(args.seconds)
        cap.stop()

        after = shot_canvas(e)
        changed = np.abs(score_sig(after) - base_score).max() > 30
        if changed:
            meta = {
                "move": {"from": src, "to": dst, "kind": kind},
                "frames": cap.count,
                "duration": cap.times[-1] - cap.times[0] if cap.times else 0,
                "fps": (len(cap.times) - 1) / (cap.times[-1] - cap.times[0])
                       if len(cap.times) > 1 else 0,
            }
            (args.out / "frames.json").write_text(json.dumps(meta, indent=2))
            cap.save_pngs()
            print("SCORED", json.dumps(meta, indent=2), flush=True)
            return 0

        # Discard the burst and continue planning.
        cap.frames.clear()
        time.sleep(0.3)

    print("no score", flush=True)
    return 1


if __name__ == "__main__":
    raise SystemExit(main())
