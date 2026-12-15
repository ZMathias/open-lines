#!/usr/bin/env python3
"""Find a move that completes a line through a propeller and record it.

The oracle is running with a patched level (minimum row size 2, high propeller
probability).  A propeller plus one coloured ball is a valid line, so moving a
ball into an empty cell next to a propeller triggers the propeller dissolve and
its TMovingMotor push.

The game must be focused and a game must already be in progress.  The script
captures a burst around the drag, waiting for the capture thread to warm up
before the move so the first frame is not already post-move.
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
from capture import WILD, detect_board, load_sprites
import record_animation as ra

CELL = 80
BOARD = (333, 116)
PROPELLERS = {"propeller0", "propeller1", "propeller2", "propeller3", "propeller4"}


def shot_canvas(e) -> np.ndarray:
    p = Path("/tmp/special_probe.xwd")
    subprocess.run(["xwd", "-root", "-silent", "-out", str(p)], env=e, check=True,
                   stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    full = ra.read_xwd(p)
    x, y = ra.ORIGIN
    return full[y:y + ra.CANVAS[1], x:x + ra.CANVAS[0]]


def cell_center(r: int, c: int) -> tuple[int, int]:
    return (ra.ORIGIN[0] + BOARD[0] + c * CELL + CELL // 2,
            ra.ORIGIN[1] + BOARD[1] + r * CELL + CELL // 2)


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


def find_move(grid):
    """Return (src, dst) for a move that puts a coloured ball next to a propeller."""
    best = None
    for r in range(9):
        for c in range(9):
            if grid[r][c] not in PROPELLERS:
                continue
            for dr, dc in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                nr, nc = r + dr, c + dc
                if not (0 <= nr < 9 and 0 <= nc < 9) or grid[nr][nc] is not None:
                    continue
                for br in range(9):
                    for bc in range(9):
                        v = grid[br][bc]
                        if v is None or v in WILD:
                            continue
                        p = path_to(grid, (br, bc), (nr, nc))
                        if p and len(p) >= 2:
                            score = len(p)
                            if best is None or score < best[0]:
                                best = (score, (br, bc), (nr, nc))
    if best is None:
        return None
    return best[1], best[2]


def focus(e) -> None:
    for win in subprocess.run(["xdotool", "search", "--name", "Arcade Lines"],
                              env=e, capture_output=True, text=True).stdout.split():
        subprocess.run(["xdotool", "windowraise", win], env=e,
                       stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        subprocess.run(["xdotool", "windowfocus", win], env=e,
                       stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    time.sleep(0.3)


def drag(src, dst, e) -> None:
    x1, y1 = cell_center(*src)
    x2, y2 = cell_center(*dst)
    subprocess.run(["xdotool", "mousemove", str(x1), str(y1), "mousedown", "1"], env=e)
    time.sleep(0.20)
    subprocess.run(["xdotool", "mousemove", str(x2), str(y2)], env=e)
    time.sleep(0.20)
    subprocess.run(["xdotool", "mouseup", "1"], env=e)


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--out", type=Path, default=Path("/tmp/oracle-special"))
    ap.add_argument("--origin", default="163,177",
                    help="canvas origin in the root screenshot")
    ap.add_argument("--seconds", type=float, default=5.0)
    ap.add_argument("--atlas", type=Path,
                    default=Path(__file__).resolve().parents[2] / "assets" / "original" /
                            "resources" / "bluestar_set3_balls.tga")
    args = ap.parse_args()

    ra.ORIGIN = tuple(int(v) for v in args.origin.split(","))
    e = ra.env()
    # Do not raise/focus here: the original scans the board when the game
    # resumes from an inactive window, which would consume the propeller
    # before the move.  The caller leaves the game focused.
    grid = detect_board(shot_canvas(e), load_sprites(args.atlas))
    rows = ["".join((grid[r][c] or ".")[:2].ljust(2) for c in range(9)) for r in range(9)]
    print("\n".join(rows))
    move = find_move(grid)
    if not move:
        print("no propeller move found", file=sys.stderr)
        return 2
    src, dst = move
    print("move", src, "->", dst)

    args.out.mkdir(parents=True, exist_ok=True)
    cap = ra.Capture(args.out, e, fps=30.0, crop=(ra.ORIGIN[0], ra.ORIGIN[1],
                                                   ra.CANVAS[0], ra.CANVAS[1]))
    cap.start()
    deadline = time.monotonic() + 8.0
    while cap.count < 5 and time.monotonic() < deadline:
        time.sleep(0.05)
    print("frames before move", cap.count)
    drag(src, dst, e)
    time.sleep(args.seconds)
    cap.stop()
    t0 = cap.times[0] if cap.times else 0.0
    meta = {
        "move": {"from": list(src), "to": list(dst)},
        "frames": len(cap.frames),
        "duration": (cap.times[-1] - t0) if cap.times else 0.0,
        "times": [t - t0 for t in cap.times],
    }
    (args.out / "frames.json").write_text(json.dumps(meta, indent=2) + "\n")
    cap.save_pngs()
    print(json.dumps(meta, indent=2))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
