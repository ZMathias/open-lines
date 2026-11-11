#!/usr/bin/env python3
"""Record a non-clearing move to measure the spawn/plop animation.

The original's new balls use the `.als` `plopping_up` animation: 16 steps,
scale 0.10 -> 1.00, measured at ~0.73 s (≈45.6 ms/step).  This tool performs a
non-scoring move, captures a 30 fps XWD burst, and reports which cells gained a
new ball.

Examples:
  # oracle at 1600x1200
  python3 record_spawn.py --out /tmp/spawn --origin 163,177
  # port window moved to the top-left
  python3 record_spawn.py --out /tmp/spawn --origin 0,0
"""
from __future__ import annotations

import argparse
import json
import subprocess
import sys
import time
from collections import deque
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
import record_animation as ra
from capture import detect_board, load_sprites

ORIGIN = (163, 177)
CELL = 80
BOARD = (333, 116)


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


def cell_center(r, c):
    return (ORIGIN[0] + BOARD[0] + c * CELL + CELL // 2,
            ORIGIN[1] + BOARD[1] + r * CELL + CELL // 2)


def drag(src, dst, env):
    x1, y1 = cell_center(*src)
    x2, y2 = cell_center(*dst)
    subprocess.run(["xdotool", "mousemove", str(x1), str(y1), "mousedown", "1"], env=env)
    time.sleep(0.12)
    subprocess.run(["xdotool", "mousemove", str(x2), str(y2)], env=env)
    time.sleep(0.12)
    subprocess.run(["xdotool", "mouseup", "1"], env=env)


def score_sig(im):
    return im[250:360, 70:310].astype(np.int16)


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--out", type=Path, default=Path("/tmp/spawn-cap"))
    ap.add_argument("--origin", default="163,177",
                    help="canvas origin in the root screenshot")
    ap.add_argument("--seconds", type=float, default=1.8)
    ap.add_argument("--atlas", type=Path,
                    default=Path(__file__).resolve().parents[2] / "assets" / "original" /
                            "resources" / "bluestar_set3_balls.tga")
    args = ap.parse_args()

    global ORIGIN
    ORIGIN = tuple(int(v) for v in args.origin.split(","))
    ra.ORIGIN = ORIGIN

    env = ra.env()
    sprites = load_sprites(args.atlas)
    im = ra.shot(env)
    base = score_sig(im)
    grid = detect_board(im, sprites)
    balls = [(r, c) for r in range(9) for c in range(9)
             if grid[r][c] and grid[r][c] != "?"]
    balls.sort(key=lambda b: abs(b[0] - 4) + abs(b[1] - 4))

    for src in balls:
        best = None
        for r in range(9):
            for c in range(9):
                if grid[r][c] is not None:
                    continue
                p = path_to(grid, src, (r, c))
                if p and (best is None or len(p) < len(best[1])):
                    best = ((r, c), p)
        if not best:
            continue
        dst = best[0]
        print("try", src, "->", dst, "piece", grid[src[0]][src[1]], flush=True)

        cap = ra.Capture(args.out, env, fps=30)
        cap.start()
        time.sleep(0.12)
        drag(src, dst, env)
        time.sleep(args.seconds)
        cap.stop()

        after = ra.shot(env)
        if np.abs(score_sig(after) - base).max() > 30:
            print("scored; retry", flush=True)
            cap.frames.clear()
            time.sleep(0.3)
            im, base = after, score_sig(after)
            grid = detect_board(im, sprites)
            continue

        cap.save_pngs()
        g1 = detect_board(after, sprites)
        new = [(r, c, g1[r][c]) for r in range(9) for c in range(9)
               if grid[r][c] is None and g1[r][c] not in (None, "?")]
        meta = {"from": src, "to": dst, "new": new, "frames": cap.count,
                "fps": (len(cap.times) - 1) / (cap.times[-1] - cap.times[0])
                       if len(cap.times) > 1 else 0}
        (args.out / "meta.json").write_text(json.dumps(meta, indent=2))
        print(json.dumps(meta, indent=2), flush=True)
        return 0

    print("no move found", flush=True)
    return 1


if __name__ == "__main__":
    raise SystemExit(main())
