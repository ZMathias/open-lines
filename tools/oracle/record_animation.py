#!/usr/bin/env python3
"""Record a scoring move from the live Arcade Lines 1.81 oracle.

The script detects the board, plans a five-in-a-row using the target-colour
strategy, and starts a high-rate XWD capture just before the move that will
clear the line.  XWD is used instead of ImageMagick ``import`` because it can
capture 1600x1200 at well over 60 fps.

The original evaluation build allows only one game per process, so start a
fresh game before running this (see ``run.sh``).

Output:
  <out>/frameNNNN.xwd      raw frames
  <out>/frameNNNN.png      converted frames (optional, --png)
  <out>/frames.json        timestamp offsets and the planned move
"""
from __future__ import annotations

import argparse
import json
import os
import struct
import subprocess
import sys
import threading
import time
from collections import Counter, deque
from pathlib import Path

import numpy as np
from PIL import Image

sys.path.insert(0, str(Path(__file__).resolve().parent))
from capture import COLORS, TWO, WILD, content_bbox, detect_board, load_sprites

ORIGIN = (163, 177)          # set3 canvas offset at 1600x1200
CELL = 80
BOARD = (333, 116)
CANVAS = (1273, 890)


def env() -> dict:
    e = dict(os.environ)
    root = Path(os.environ.get("ORACLE_PREFIX", Path.home() / "opt/arcade/root"))
    e["LD_LIBRARY_PATH"] = str(root / "usr/lib")
    e["DISPLAY"] = os.environ.get("ORACLE_DISPLAY", ":99")
    e["PATH"] = str(root / "usr/bin") + ":" + e.get("PATH", "")
    return e


def read_xwd(path: Path) -> np.ndarray:
    data = path.read_bytes()
    hdr = struct.unpack(">25I", data[:100])
    (header_size, _version, _format, _depth, w, h, _xoff, byte_order,
     _unit, _bit_order, _pad, bpp, bytes_per_line, _visual, _rm, _gm, _bm,
     _bits, _cmap, ncolors, _ww, _wh, _wx, _wy, _bdr) = hdr
    off = header_size + ncolors * 12
    px = np.frombuffer(data, dtype=np.uint8, count=bytes_per_line * h,
                       offset=off).reshape(h, bytes_per_line)
    if bpp == 32:
        arr = px[:, :w * 4].reshape(h, w, 4)
        # x86 XWD is LSBFirst, 0x00RRGGBB in memory => B,G,R,X.
        return arr[:, :, [2, 1, 0]] if byte_order == 0 else arr[:, :, [1, 2, 3]]
    if bpp == 24:
        arr = px[:, :w * 3].reshape(h, w, 3)
        return arr[:, :, [2, 1, 0]] if byte_order == 0 else arr
    raise SystemExit(f"unsupported XWD bits_per_pixel={bpp}")


class Capture(threading.Thread):
    """Capture XWD frames into memory.

    /tmp is a small tmpfs on this machine, so writing hundreds of 7.7 MB XWD
    files is not viable.  Each frame is read into a numpy array immediately and
    the temporary XWD file is overwritten on the next iteration.
    """

    def __init__(self, out: Path, env_: dict, fps: float = 30.0, crop=None):
        super().__init__(daemon=True)
        self.out = out
        self.env = env_
        self.fps = max(1.0, fps)
        self.crop = crop
        self.stop_flag = threading.Event()
        self.times: list[float] = []
        self.frames: list[np.ndarray] = []
        self.count = 0

    def run(self) -> None:
        self.out.mkdir(parents=True, exist_ok=True)
        tmp = self.out / ".capture.xwd"
        interval = 1.0 / self.fps
        next_t = time.monotonic()
        while not self.stop_flag.is_set():
            t = time.monotonic()
            subprocess.run(["xwd", "-root", "-silent", "-out", str(tmp)],
                           env=self.env, check=False,
                           stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
            img = read_xwd(tmp)
            if self.crop:
                x, y, w, h = self.crop
                img = img[y:y + h, x:x + w]
            self.frames.append(img.copy())
            self.times.append(t)
            self.count += 1
            next_t += interval
            delay = next_t - time.monotonic()
            if delay > 0:
                time.sleep(delay)
        try:
            tmp.unlink()
        except FileNotFoundError:
            pass

    def stop(self) -> None:
        self.stop_flag.set()
        self.join(timeout=5.0)

    def save_pngs(self, directory: Path | None = None) -> None:
        directory = directory or self.out
        directory.mkdir(parents=True, exist_ok=True)
        for i, img in enumerate(self.frames):
            Image.fromarray(img).save(directory / f"frame{i:04d}.png")

    def save_npz(self, path: Path) -> None:
        np.savez_compressed(path, frames=np.stack(self.frames),
                            times=np.array(self.times, dtype=np.float64))


def shot(env_: dict) -> np.ndarray:
    p = Path("/tmp/anim_probe.xwd")
    subprocess.run(["xwd", "-root", "-silent", "-out", str(p)],
                   env=env_, check=True, stdout=subprocess.DEVNULL,
                   stderr=subprocess.DEVNULL)
    full = read_xwd(p)
    x, y = ORIGIN
    return full[y:y + CANVAS[1], x:x + CANVAS[0]]


def fits(v: str | None, target: str) -> bool:
    if v is None:
        return False
    if v == target or v in WILD:
        return True
    return v in TWO and target in TWO[v]


def cell_center(r: int, c: int) -> tuple[int, int]:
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


def nearest_empty(grid, src, avoid=None):
    best = None
    for r in range(9):
        for c in range(9):
            if grid[r][c] is not None:
                continue
            if avoid and avoid(r, c):
                continue
            p = path_to(grid, src, (r, c))
            if p and (best is None or len(p) < len(best[1])):
                best = ((r, c), p)
    return best[0] if best else None


def drag(src, dst, env_: dict) -> None:
    x1, y1 = cell_center(*src)
    x2, y2 = cell_center(*dst)
    subprocess.run(["xdotool", "mousemove", str(x1), str(y1), "mousedown", "1"], env=env_)
    time.sleep(0.10)
    subprocess.run(["xdotool", "mousemove", str(x2), str(y2)], env=env_)
    time.sleep(0.10)
    subprocess.run(["xdotool", "mouseup", "1"], env=env_)


def line_runs(grid, target):
    """Return (kind, index, start) for every 5-cell run that would clear."""
    runs = []
    for r in range(9):
        for c in range(5):
            if all(fits(grid[r][c + k], target) for k in range(5)):
                runs.append(("row", r, c))
    for c in range(9):
        for r in range(5):
            if all(fits(grid[r + k][c], target) for k in range(5)):
                runs.append(("col", c, r))
    for r in range(5):
        for c in range(5):
            if all(fits(grid[r + k][c + k], target) for k in range(5)):
                runs.append(("diag", r, c))
            if all(fits(grid[r + k][c + 4 - k], target) for k in range(5)):
                runs.append(("anti", r, c + 4))
    return runs


def plan_move(grid, target, avoid_ball=None):
    """Pick a line and the next move that advances it.

    Only balls from outside the chosen line are placed into it; moving a
    fitting ball between two slots of the same line does not make progress.
    """
    def score_cells(cells):
        return (2 * sum(1 for r_, c_ in cells if fits(grid[r_][c_], target))
                + 2 * sum(1 for r_, c_ in cells if grid[r_][c_] is None)
                - 4 * sum(1 for r_, c_ in cells
                          if grid[r_][c_] is not None and not fits(grid[r_][c_], target)))

    best = None
    for r in range(9):
        for c0 in range(5):
            cells = [(r, c0 + k) for k in range(5)]
            sc = score_cells(cells)
            if best is None or sc > best[0]:
                best = (sc, cells)
    for c in range(9):
        for r0 in range(5):
            cells = [(r0 + k, c) for k in range(5)]
            sc = score_cells(cells)
            if best is None or sc > best[0]:
                best = (sc, cells)
    if best is None:
        return None
    _, cells = best
    line_set = set(cells)

    # Place a fitting ball from outside the line into an empty slot.
    balls = [(r, c) for r in range(9) for c in range(9)
             if (r, c) not in line_set and grid[r][c] is not None
             and fits(grid[r][c], target) and (r, c) != avoid_ball]
    balls.sort(key=lambda b: min(abs(b[0] - r) + abs(b[1] - c) for r, c in cells))
    for dst in cells:
        if grid[dst[0]][dst[1]] is not None:
            continue
        for b in balls:
            if path_to(grid, b, dst):
                return b, dst, cells, True

    # Evict a non-fitting occupant of the line.
    for r, c in cells:
        v = grid[r][c]
        if v is not None and not fits(v, target):
            dst = nearest_empty(grid, (r, c), avoid=lambda rr, cc: (rr, cc) in line_set)
            if dst:
                return (r, c), dst, cells, False

    # Filler: move a ball outside the line to open a route.
    for b in [(r, c) for r in range(9) for c in range(9)
              if grid[r][c] is not None and (r, c) not in line_set]:
        dst = nearest_empty(grid, b)
        if dst:
            return b, dst, cells, False
    return None


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--out", type=Path, default=Path("/tmp/arcade-anim"))
    ap.add_argument("--seconds", type=float, default=2.6)
    ap.add_argument("--png", action="store_true")
    ap.add_argument("--atlas", type=Path,
                    default=Path(__file__).resolve().parents[2] / "assets" / "original" /
                            "resources" / "bluestar_set3_balls.tga")
    args = ap.parse_args()

    e = env()
    sprites = load_sprites(args.atlas)
    grid = detect_board(shot(e), sprites)
    counts = Counter(v for row in grid for v in row if v)
    print("board:", counts, flush=True)
    target = max(COLORS, key=lambda col: sum(1 for row in grid for v in row if fits(v, col)))
    print("target:", target, flush=True)

    # Advance the plan until a move would clear a line.
    avoid_ball = None
    for step in range(60):
        grid = detect_board(shot(e), sprites)
        move = plan_move(grid, target, avoid_ball)
        if move is None:
            print("no move", flush=True)
            return 1
        src, dst, cells, placing = move
        piece = grid[src[0]][src[1]]

        simulated = [row[:] for row in grid]
        simulated[src[0]][src[1]] = None
        simulated[dst[0]][dst[1]] = piece
        clears = line_runs(simulated, target) if placing else []

        if clears:
            print(f"scoring move {src}->{dst} clears {clears}", flush=True)
            args.out.mkdir(parents=True, exist_ok=True)
            cap = Capture(args.out, e)
            cap.start()
            time.sleep(0.15)
            drag(src, dst, e)
            time.sleep(args.seconds)
            cap.stop()
            meta = {
                "move": {"from": src, "to": dst, "piece": piece},
                "clears": clears,
                "frames": cap.count,
                "duration": cap.times[-1] - cap.times[0] if cap.times else 0,
                "fps": (len(cap.times) - 1) / (cap.times[-1] - cap.times[0])
                       if len(cap.times) > 1 else 0,
            }
            (args.out / "frames.json").write_text(json.dumps(meta, indent=2))
            print(json.dumps(meta, indent=2), flush=True)
            if args.png:
                cap.save_pngs()
            return 0

        print(f"step {step}: {src}->{dst} line={cells} placing={placing}", flush=True)
        drag(src, dst, e)
        time.sleep(1.6)
        # If we just evicted a ball, do not immediately put it back.
        avoid_ball = dst if not placing else None
    print("no scoring move found", flush=True)
    return 1


if __name__ == "__main__":
    raise SystemExit(main())
