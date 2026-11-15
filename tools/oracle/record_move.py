#!/usr/bin/env python3
"""Record one explicit oracle move at 30 fps.

The live game is already running and a game is in progress.  This captures a
burst of XWD frames around a drag from one board cell to another, so special
pieces (propeller slide, dynamite explosion) can be measured frame by frame.

Usage:
  python3 record_move.py --from 5,1 --to 4,1 --out /tmp/oracle-move --seconds 4
"""
from __future__ import annotations

import argparse
import json
import subprocess
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import record_animation as ra


def cell_center(r: int, c: int) -> tuple[int, int]:
    return (ra.ORIGIN[0] + ra.BOARD[0] + c * ra.CELL + ra.CELL // 2,
            ra.ORIGIN[1] + ra.BOARD[1] + r * ra.CELL + ra.CELL // 2)


def drag(src, dst, e) -> None:
    x1, y1 = cell_center(*src)
    x2, y2 = cell_center(*dst)
    subprocess.run(["xdotool", "mousemove", str(x1), str(y1), "mousedown", "1"], env=e)
    time.sleep(0.20)
    subprocess.run(["xdotool", "mousemove", str(x2), str(y2)], env=e)
    time.sleep(0.20)
    subprocess.run(["xdotool", "mouseup", "1"], env=e)


def clear_input(e) -> None:
    """Release any button left down by an interrupted drag and park the mouse."""
    for button in ("1", "2", "3"):
        subprocess.run(["xdotool", "mouseup", button], env=e,
                       stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    subprocess.run(["xdotool", "mousemove", "10", "10"], env=e,
                   stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    time.sleep(0.2)


def focus_game(e) -> None:
    """Give the Wine window input focus and clear any stale selection.

    Clicking an empty cell is not safe: the original keeps the last piece
    selected, so that click would move it.  Escape clears the selection.
    """
    for win in subprocess.run(["xdotool", "search", "--name", "Arcade Lines"],
                              env=e, capture_output=True, text=True).stdout.split():
        subprocess.run(["xdotool", "windowraise", win], env=e,
                       stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        subprocess.run(["xdotool", "windowfocus", win], env=e,
                       stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    time.sleep(0.3)


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--from", dest="src", required=True, help="row,col")
    ap.add_argument("--to", dest="dst", required=True, help="row,col")
    ap.add_argument("--out", type=Path, default=Path("/tmp/oracle-move"))
    ap.add_argument("--seconds", type=float, default=4.0)
    ap.add_argument("--delay", type=float, default=0.35)
    args = ap.parse_args()

    src = tuple(int(v) for v in args.src.split(","))
    dst = tuple(int(v) for v in args.dst.split(","))
    e = ra.env()
    args.out.mkdir(parents=True, exist_ok=True)

    # The caller leaves the game focused.  Do not re-focus: a focus event can
    # make the original scan the board and consume a line that is already
    # present before the capture starts.
    clear_input(e)
    cap = ra.Capture(args.out, e, fps=30.0, crop=(ra.ORIGIN[0], ra.ORIGIN[1],
                                                   ra.CANVAS[0], ra.CANVAS[1]))
    cap.start()
    # The first xwd call can take longer than a second while the X server
    # warms up.  Wait for a few real frames before starting the move so the
    # animation cannot slip into the pre-roll.
    deadline = time.monotonic() + 8.0
    while cap.count < 5 and time.monotonic() < deadline:
        time.sleep(0.05)
    time.sleep(args.delay)
    drag(src, dst, e)
    time.sleep(max(0.1, args.seconds - args.delay))
    cap.stop()

    t0 = cap.times[0] if cap.times else 0.0
    meta = {
        "move": {"from": list(src), "to": list(dst)},
        "frames": len(cap.frames),
        "duration": (cap.times[-1] - t0) if cap.times else 0.0,
        "fps": (len(cap.frames) - 1) / (cap.times[-1] - t0) if len(cap.frames) > 1 else 0.0,
        "times": [t - t0 for t in cap.times],
    }
    (args.out / "frames.json").write_text(json.dumps(meta, indent=2) + "\n")
    cap.save_pngs()
    print(json.dumps(meta, indent=2))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
