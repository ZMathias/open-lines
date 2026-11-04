#!/usr/bin/env python3
"""Copy the original Arcade Lines data into the git-ignored assets/original/.

Usage:
    python3 tools/extract_assets.py --src /path/to/extracted/app

The source folder must contain:
    resources/
    sound/
    fpl/

If you only have the installer, extract it first with innoextract:
    innoextract -e -d extracted ArcadeLinesSetup.exe
    python3 tools/extract_assets.py --src extracted/app

The script never modifies the source. It copies the original assets locally;
they are intentionally excluded from git.
"""

from __future__ import annotations

import argparse
import shutil
from pathlib import Path


def copy_tree(src: Path, dst: Path) -> None:
    if not src.is_dir():
        raise SystemExit(f"missing folder: {src}")
    if dst.exists():
        shutil.rmtree(dst)
    shutil.copytree(src, dst)
    print(f"copied {src} -> {dst}")


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("--src", required=True, help="extracted Arcade Lines app folder")
    ap.add_argument("--dst", default="assets/original", help="destination (default: assets/original)")
    args = ap.parse_args()

    src = Path(args.src).expanduser().resolve()
    dst = Path(args.dst).expanduser().resolve()

    if not (src / "resources").is_dir():
        raise SystemExit(f"{src} does not look like an Arcade Lines app folder (no resources/)")

    dst.mkdir(parents=True, exist_ok=True)
    copy_tree(src / "resources", dst / "resources")
    copy_tree(src / "sound", dst / "sound")
    copy_tree(src / "fpl", dst / "fpl")

    print()
    print("Done. The game can now auto-detect assets/original/ when run from the repo root.")
    print("The original assets are ignored by git; do not commit them.")
    print("The .fpl files are decrypted at runtime. No pre-decryption step is required.")


if __name__ == "__main__":
    main()
