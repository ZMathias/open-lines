#!/usr/bin/env python3
"""Copy the original Arcade Lines data into the git-ignored assets/original/.

Usage:
    python3 tools/extract_assets.py --src /path/to/extracted/app

The source folder must contain:
    resources/
    sound/
    fpl/

It should also contain the original Arcade Lines.exe; its TGAMEOVERFORM
bitmap is extracted to resources/gameover.jpg.  The 1.81 EXE is UPX-packed,
so pass --upx if the unpacker is not on PATH.

If you only have the installer, extract it first with innoextract:
    innoextract -e -d extracted ArcadeLinesSetup.exe
    python3 tools/extract_assets.py --src extracted/app

The script never modifies the source. It copies the original assets locally;
they are intentionally excluded from git.
"""

from __future__ import annotations

import argparse
import shutil
import struct
import subprocess
import tempfile
from pathlib import Path


def copy_tree(src: Path, dst: Path) -> None:
    if not src.is_dir():
        raise SystemExit(f"missing folder: {src}")
    if dst.exists():
        shutil.rmtree(dst)
    shutil.copytree(src, dst)
    print(f"copied {src} -> {dst}")


def _rva_to_offset(p: bytes, sections: list[tuple[int, int, int, int]], rva: int) -> int | None:
    for va, vsize, raw, rawsize in sections:
        if va <= rva < va + max(vsize, rawsize):
            return raw + (rva - va)
    return None


def _resource_data(p: bytes) -> list[bytes]:
    """Return every leaf payload in the PE resource directory."""
    pe = struct.unpack_from("<I", p, 0x3C)[0]
    if p[pe:pe + 4] != b"PE\0\0":
        return []
    num_sections = struct.unpack_from("<H", p, pe + 6)[0]
    opt = pe + 24
    magic = struct.unpack_from("<H", p, opt)[0]
    dd = opt + (112 if magic == 0x20B else 96)
    res_rva, res_size = struct.unpack_from("<II", p, dd + 16)
    section_table = opt + struct.unpack_from("<H", p, pe + 20)[0]
    sections = []
    for i in range(num_sections):
        off = section_table + i * 40
        vsize, vaddr, rawsize, rawptr = struct.unpack_from("<IIII", p, off + 8)
        sections.append((vaddr, vsize, rawptr, rawsize))
    base = _rva_to_offset(p, sections, res_rva)
    if base is None or res_size == 0:
        return []

    blobs: list[bytes] = []

    def walk(off: int, depth: int) -> None:
        _chars, _ts, _ms = struct.unpack_from("<III", p, base + off)
        named = struct.unpack_from("<H", p, base + off + 12)[0]
        ids = struct.unpack_from("<H", p, base + off + 14)[0]
        for i in range(named + ids):
            _name, child = struct.unpack_from("<II", p, base + off + 16 + i * 8)
            if child & 0x80000000:
                walk(child & 0x7FFFFFFF, depth + 1)
            else:
                entry = base + child
                data_rva, size = struct.unpack_from("<II", p, entry)
                data_off = _rva_to_offset(p, sections, data_rva)
                if data_off is not None and size:
                    blobs.append(p[data_off:data_off + size])

    walk(0, 0)
    return blobs


def extract_gameover(exe: Path, dst: Path, upx: str | None) -> bool:
    """Pull TGAMEOVERFORM.Image1.Picture.Data out of the original EXE.

    The shipped EXE is UPX-packed.  When it still is, this needs `upx` (either
    next to the app or passed with --upx) to make a temporary unpacked copy.
    """
    if not exe.is_file():
        print(f"skip game-over bitmap: {exe} not found")
        return False

    with tempfile.TemporaryDirectory(prefix="arcade-lines-") as tmp:
        plain = exe
        raw = exe.read_bytes()
        if b"UPX!" in raw[:1 << 20] or b"UPX0" in raw[:1 << 20]:
            unpacker = upx or shutil.which("upx")
            if not unpacker:
                print("skip game-over bitmap: EXE is UPX-packed and no upx was found")
                return False
            plain = Path(tmp) / "unpacked.exe"
            result = subprocess.run([unpacker, "-d", "-o", str(plain), str(exe)],
                                    stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                                    text=True)
            if result.returncode != 0 or not plain.is_file():
                print("skip game-over bitmap: upx -d failed")
                print(result.stdout[-500:])
                return False

        data = plain.read_bytes()
        candidates: list[bytes] = []
        for blob in _resource_data(data):
            if not blob.startswith(b"TPF0") or b"TGameOverForm" not in blob[:64]:
                continue
            start = blob.find(b"\xff\xd8\xff")
            if start < 0:
                continue
            end = blob.find(b"\xff\xd9", start + 3)
            if end > start:
                candidates.append(blob[start:end + 2])

        if not candidates:
            print("skip game-over bitmap: TGAMEOVERFORM JPEG not found")
            return False

        jpeg = max(candidates, key=len)
        dst.parent.mkdir(parents=True, exist_ok=True)
        dst.write_bytes(jpeg)
        print(f"extracted game-over bitmap -> {dst} ({len(jpeg)} bytes)")
        return True


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("--src", required=True, help="extracted Arcade Lines app folder")
    ap.add_argument("--dst", default="assets/original", help="destination (default: assets/original)")
    ap.add_argument("--upx", help="path to the UPX executable (needed for the shipped packed EXE)")
    args = ap.parse_args()

    src = Path(args.src).expanduser().resolve()
    dst = Path(args.dst).expanduser().resolve()

    if not (src / "resources").is_dir():
        raise SystemExit(f"{src} does not look like an Arcade Lines app folder (no resources/)")

    dst.mkdir(parents=True, exist_ok=True)
    copy_tree(src / "resources", dst / "resources")
    copy_tree(src / "sound", dst / "sound")
    copy_tree(src / "fpl", dst / "fpl")
    extract_gameover(src / "Arcade Lines.exe", dst / "resources" / "gameover.jpg", args.upx)

    print()
    print("Done. The game can now auto-detect assets/original/ when run from the repo root.")
    print("The original assets are ignored by git; do not commit them.")
    print("The .fpl files are decrypted at runtime. No pre-decryption step is required.")


if __name__ == "__main__":
    main()
