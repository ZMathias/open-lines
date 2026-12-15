#!/usr/bin/env python3
"""Copy the original Arcade Lines data into the git-ignored assets/original/.

Usage:
    python3 tools/extract_assets.py --src /path/to/extracted/app

The source folder must contain:
    resources/
    sound/
    fpl/

If present, hints/ and languages.rc are also copied.

It should also contain the original Arcade Lines.exe (or pass --unpacked-exe
pointing to an already-unpacked EXE such as Arcade Lines.original.exe); its
DFM TPF0 forms (TGAMEOVERFORM, TTUTORIALFORM, TPERSONALLETTER) are extracted
into resources/.  The 1.81 EXE is UPX-packed, so pass --upx if the unpacker
is not on PATH and --unpacked-exe is not used.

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


EXTRACTED_RESOURCE_FILES = (
    "gameover.jpg",
    *(f"tutorial_page{i}.jpg" for i in range(1, 6)),
    *(f"personal_{i}.jpg" for i in range(3)),
)


def copy_tree(src: Path, dst: Path) -> None:
    if not src.is_dir():
        raise SystemExit(f"missing folder: {src}")
    if dst.exists():
        shutil.rmtree(dst)
    shutil.copytree(src, dst)
    print(f"copied {src} -> {dst}")


def copy_file(src: Path, dst: Path) -> None:
    if not src.is_file():
        raise SystemExit(f"missing file: {src}")
    dst.parent.mkdir(parents=True, exist_ok=True)
    shutil.copy2(src, dst)
    print(f"copied {src} -> {dst}")


def _rva_to_offset(sections: list[tuple[int, int, int, int]], rva: int) -> int | None:
    for va, _vsize, raw, rawsize in sections:
        if rawsize > 0 and va <= rva < va + rawsize:
            return raw + (rva - va)
    return None


def _parse_pe_resources(p: bytes) -> list[tuple[str, str, bytes]]:
    """Return (type_label, name_label, payload) for each PE resource leaf."""
    if len(p) < 0x40:
        return []
    pe = struct.unpack_from("<I", p, 0x3C)[0]
    if pe + 24 > len(p) or p[pe:pe + 4] != b"PE\0\0":
        return []
    num_sections = struct.unpack_from("<H", p, pe + 6)[0]
    opt = pe + 24
    if opt + 2 > len(p):
        return []
    magic = struct.unpack_from("<H", p, opt)[0]
    dd = opt + (112 if magic == 0x20B else 96)
    if dd + 24 > len(p):
        return []
    res_rva, res_size = struct.unpack_from("<II", p, dd + 16)
    section_table = opt + struct.unpack_from("<H", p, pe + 20)[0]
    if section_table + num_sections * 40 > len(p):
        return []
    sections = []
    for i in range(num_sections):
        off = section_table + i * 40
        vsize, vaddr, rawsize, rawptr = struct.unpack_from("<IIII", p, off + 8)
        sections.append((vaddr, vsize, rawptr, rawsize))
    base = _rva_to_offset(sections, res_rva)
    if base is None or res_size == 0:
        return []

    def read_label(name_val: int) -> str:
        if name_val & 0x80000000:
            str_off = base + (name_val & 0x7FFFFFFF)
            if str_off + 2 > len(p):
                return ""
            length = struct.unpack_from("<H", p, str_off)[0]
            end = str_off + 2 + length * 2
            return p[str_off + 2:end].decode("utf-16le", errors="replace")
        return str(name_val)

    entries: list[tuple[str, str, bytes]] = []
    visited_dirs: set[int] = set()

    def walk(off: int, depth: int, type_lbl: str, name_lbl: str) -> None:
        if depth > 16 or off in visited_dirs:
            return
        visited_dirs.add(off)
        if base + off + 16 > len(p):
            return
        _chars, _ts, _ms = struct.unpack_from("<III", p, base + off)
        named = struct.unpack_from("<H", p, base + off + 12)[0]
        ids = struct.unpack_from("<H", p, base + off + 14)[0]
        for i in range(named + ids):
            item_off = base + off + 16 + i * 8
            if item_off + 8 > len(p):
                break
            name_val, child = struct.unpack_from("<II", p, item_off)
            label = read_label(name_val)
            next_type = label if depth == 0 else type_lbl
            next_name = label if depth == 1 else name_lbl
            if child & 0x80000000:
                walk(child & 0x7FFFFFFF, depth + 1, next_type, next_name)
            else:
                entry = base + child
                if entry + 8 > len(p):
                    continue
                data_rva, size = struct.unpack_from("<II", p, entry)
                data_off = _rva_to_offset(sections, data_rva)
                if data_off is not None and size and data_off + size <= len(p):
                    entries.append((next_type, next_name, p[data_off:data_off + size]))

    walk(0, 0, "", "")
    return entries


def _resource_data(p: bytes) -> list[bytes]:
    """Return every leaf payload in the PE resource directory."""
    return [blob for _typ, _name, blob in _parse_pe_resources(p)]


def _rcdata_forms(p: bytes) -> dict[str, bytes]:
    """Return TPF0 DFM form payloads from PE RCDATA keyed by uppercase resource name."""
    forms: dict[str, bytes] = {}
    for typ, name, blob in _parse_pe_resources(p):
        if typ.upper() in ("10", "RCDATA") and blob.startswith(b"TPF0"):
            forms.setdefault(name.upper(), blob)
    return forms


def _jpeg_length(blob: bytes, start: int) -> int | None:
    """Return byte length of the JPEG starting at `start` using marker framing.

    Walking segment lengths avoids stopping prematurely on FF D9 bytes inside
    embedded APP13 (Photoshop) preview thumbnails.
    """
    n = len(blob)
    if start + 2 > n or blob[start:start + 2] != b"\xff\xd8":
        return None
    pos = start + 2
    while pos < n:
        while pos < n and blob[pos] != 0xFF:
            pos += 1
        while pos < n and blob[pos] == 0xFF:
            pos += 1
        if pos >= n:
            return None
        marker = blob[pos]
        pos += 1
        if marker == 0x00 or marker == 0x01 or (0xD0 <= marker <= 0xD8):
            continue
        if marker == 0xD9:
            return pos - start
        if pos + 2 > n:
            return None
        seglen = struct.unpack_from(">H", blob, pos)[0]
        if seglen < 2 or pos + seglen > n:
            return None
        pos += seglen
        if marker == 0xDA:  # Start of Scan: skip byte-stuffed entropy data.
            while pos + 1 < n:
                if blob[pos] == 0xFF:
                    nxt = blob[pos + 1]
                    if nxt == 0x00 or (0xD0 <= nxt <= 0xD7):
                        pos += 2
                        continue
                    if nxt == 0xFF:
                        pos += 1
                        continue
                    break
                pos += 1
    return None


def _extract_dfm_jpegs(blob: bytes) -> list[bytes]:
    """Extract all valid JPEG streams embedded inside a TPF0 DFM blob in order."""
    jpegs: list[bytes] = []
    pos = 0
    while True:
        start = blob.find(b"\xff\xd8\xff", pos)
        if start < 0:
            break
        jlen = _jpeg_length(blob, start)
        if jlen is None:
            pos = start + 3
            continue
        jpegs.append(blob[start:start + jlen])
        pos = start + jlen
    return jpegs


def _is_upx_packed(raw: bytes) -> bool:
    return b"UPX!" in raw[:1 << 20] or b"UPX0" in raw[:1 << 20]


def _read_exe_bytes(exe: Path, upx: str | None) -> bytes | None:
    """Load PE bytes from `exe`, running `upx -d` into a temp file if UPX-packed."""
    if not exe.is_file():
        return None
    raw = exe.read_bytes()
    if not _is_upx_packed(raw):
        return raw

    unpacker = upx or shutil.which("upx")
    if not unpacker:
        print(f"skip DFM bitmap extraction: {exe} is UPX-packed and no upx was found")
        return None

    with tempfile.TemporaryDirectory(prefix="arcade-lines-") as tmp:
        plain = Path(tmp) / "unpacked.exe"
        result = subprocess.run([unpacker, "-d", "-o", str(plain), str(exe)],
                                stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                                text=True)
        if result.returncode != 0 or not plain.is_file():
            print("skip DFM bitmap extraction: upx -d failed")
            print(result.stdout[-500:])
            return None
        return plain.read_bytes()


def _load_exe_bytes(unpacked_exe: Path | None, packed_exe: Path, upx: str | None) -> bytes | None:
    """Resolve PE bytes from --unpacked-exe first, or fall back to packed_exe + --upx."""
    if unpacked_exe is not None:
        if not unpacked_exe.is_file():
            raise SystemExit(f"unpacked EXE not found: {unpacked_exe}")
        data = _read_exe_bytes(unpacked_exe, upx)
        if data is None:
            raise SystemExit(f"could not read unpacked EXE: {unpacked_exe}")
        return data

    if not packed_exe.is_file():
        print(f"skip DFM bitmap extraction: {packed_exe} not found")
        return None
    return _read_exe_bytes(packed_exe, upx)


def extract_dfm_bitmaps(exe_bytes: bytes, resources_dst: Path) -> list[Path]:
    """Extract DFM TPF0 JPEGs into `resources_dst` and return written file paths."""
    forms = _rcdata_forms(exe_bytes)
    resources_dst.mkdir(parents=True, exist_ok=True)
    written: list[Path] = []

    gameover_blob = forms.get("TGAMEOVERFORM")
    if gameover_blob is None:
        print("skip game-over bitmap: TGAMEOVERFORM RCDATA not found")
    else:
        candidates = _extract_dfm_jpegs(gameover_blob)
        if not candidates:
            print("skip game-over bitmap: TGAMEOVERFORM JPEG not found")
        else:
            jpeg = max(candidates, key=len)
            out = resources_dst / "gameover.jpg"
            out.write_bytes(jpeg)
            written.append(out)
            print(f"extracted game-over bitmap -> {out} ({len(jpeg)} bytes)")

    tutorial_blob = forms.get("TTUTORIALFORM")
    if tutorial_blob is None:
        raise RuntimeError("TTUTORIALFORM RCDATA not found")
    tutorial_pages = [b for b in _extract_dfm_jpegs(tutorial_blob) if len(b) > 8000]
    if len(tutorial_pages) != 5:
        raise RuntimeError(
            f"expected 5 tutorial page JPEGs (>8000 bytes) in TTUTORIALFORM, got {len(tutorial_pages)}"
        )
    # TTUTORIALFORM stores its 5 TImage streams starting with page 5 first in the DFM;
    # rotate so tutorial_page1..5.jpg match logical tutorial slides 1..5.
    tutorial_pages = tutorial_pages[1:] + tutorial_pages[:1]
    for idx, jpeg in enumerate(tutorial_pages, start=1):
        out = resources_dst / f"tutorial_page{idx}.jpg"
        out.write_bytes(jpeg)
        written.append(out)
        print(f"extracted tutorial page {idx} -> {out} ({len(jpeg)} bytes)")

    personal_blob = forms.get("TPERSONALLETTER")
    if personal_blob is None:
        raise RuntimeError("TPERSONALLETTER RCDATA not found")
    personal_imgs = _extract_dfm_jpegs(personal_blob)
    if len(personal_imgs) != 3:
        raise RuntimeError(
            f"expected 3 JPEGs in TPERSONALLETTER, got {len(personal_imgs)}"
        )
    for idx, jpeg in enumerate(personal_imgs):
        out = resources_dst / f"personal_{idx}.jpg"
        out.write_bytes(jpeg)
        written.append(out)
        print(f"extracted personal letter image {idx} -> {out} ({len(jpeg)} bytes)")

    return written


def extract_gameover(exe: Path, dst: Path, upx: str | None) -> bool:
    """Pull TGAMEOVERFORM.Image1.Picture.Data out of the original EXE."""
    data = _read_exe_bytes(exe, upx)
    if data is None:
        return False
    blob = _rcdata_forms(data).get("TGAMEOVERFORM")
    if blob is None:
        print("skip game-over bitmap: TGAMEOVERFORM JPEG not found")
        return False
    candidates = _extract_dfm_jpegs(blob)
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
    ap.add_argument("--unpacked-exe", help="path to an already-unpacked EXE to read DFM TPF0 resources directly")
    args = ap.parse_args()

    src = Path(args.src).expanduser().resolve()
    dst = Path(args.dst).expanduser().resolve()

    if not (src / "resources").is_dir():
        raise SystemExit(f"{src} does not look like an Arcade Lines app folder (no resources/)")
    if src == dst or src in dst.parents or dst in src.parents:
        raise SystemExit(f"refusing overlapping --src {src} and --dst {dst}")

    dst.mkdir(parents=True, exist_ok=True)
    resources_dst = dst / "resources"
    preserved: dict[str, bytes] = {}
    if resources_dst.is_dir():
        for name in EXTRACTED_RESOURCE_FILES:
            existing = resources_dst / name
            if existing.is_file():
                preserved[name] = existing.read_bytes()

    extracted_names: set[str] = set()
    try:
        copy_tree(src / "resources", resources_dst)
        copy_tree(src / "sound", dst / "sound")
        copy_tree(src / "fpl", dst / "fpl")
        if (src / "hints").is_dir():
            copy_tree(src / "hints", dst / "hints")
        else:
            print(f"skip hints: {src / 'hints'} not found")
        if (src / "languages.rc").is_file():
            copy_file(src / "languages.rc", dst / "languages.rc")
        else:
            print(f"skip languages.rc: {src / 'languages.rc'} not found")

        unpacked_exe = Path(args.unpacked_exe).expanduser().resolve() if args.unpacked_exe else None
        exe_bytes = _load_exe_bytes(unpacked_exe, src / "Arcade Lines.exe", args.upx)
        if exe_bytes is not None:
            extracted_names = {p.name for p in extract_dfm_bitmaps(exe_bytes, resources_dst)}
    finally:
        for name, payload in preserved.items():
            if name not in extracted_names:
                target = resources_dst / name
                if target.parent.is_dir() and not target.exists():
                    target.write_bytes(payload)
                    print(f"preserved existing {target} ({len(payload)} bytes)")

    print()
    print("Done. The game can now auto-detect assets/original/ when run from the repo root.")
    print("The original assets are ignored by git; do not commit them.")
    print("The .fpl files are decrypted at runtime. No pre-decryption step is required.")


if __name__ == "__main__":
    main()
