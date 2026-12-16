#!/usr/bin/env python3
"""Deterministically build self-contained 2x and 4x HD asset packs from assets/original.

Zero AI or generative models are used. All artwork is upscaled purely via
classical DSP filters (optional JPEG deblocking + ImageMagick EWA LanczosSharp,
16px edge-padded sprite-tile isolation from the original .als rects, gentle
alpha rim tightening, and 4:4:4 high-quality encoding).
"""

from __future__ import annotations

import argparse
from concurrent.futures import ThreadPoolExecutor, wait
from pathlib import Path
import re
import shutil
import subprocess
import tempfile
from typing import Dict, List, Optional, Tuple

import numpy as np
from PIL import Image


MAGICK = shutil.which("magick") or "/usr/bin/magick"
FFMPEG = shutil.which("ffmpeg")

TILE_PAD = 16


def has_ffmpeg_deblock() -> bool:
    """Return True if ffmpeg supports the deblock video filter."""
    if not FFMPEG:
        return False
    res = subprocess.run(
        [FFMPEG, "-hide_banner", "-filters"],
        capture_output=True,
        text=True,
        check=False,
    )
    return " deblock " in res.stdout


USE_FFMPEG_DEBLOCK = has_ffmpeg_deblock()


def parse_als_rects(als_dir: Path) -> Tuple[Dict[str, List[Tuple[int, int, int, int]]], Dict[str, List[Tuple[int, int, int, int]]]]:
    """Extract unique sprite and alpha rects keyed by normalized texture filename."""
    dib_rects: Dict[str, List[Tuple[int, int, int, int]]] = {}
    alpha_rects: Dict[str, List[Tuple[int, int, int, int]]] = {}

    def add_rect(store: Dict[str, List[Tuple[int, int, int, int]]], fname: str, coords: str) -> None:
        parts = [int(p.strip()) for p in coords.split(",") if p.strip()]
        if len(parts) != 4:
            return
        x0, y0, x1, y1 = parts
        if x1 <= x0 or y1 <= y0:
            return
        key = fname.strip().lower()
        lst = store.setdefault(key, [])
        rect = (x0, y0, x1, y1)
        if rect not in lst:
            lst.append(rect)

    for als_path in sorted(als_dir.glob("Blue Star_Set*.als")):
        txt = als_path.read_text(encoding="latin-1")

        for m in re.finditer(r"<dibcollection\b([^>]*)>(.*?)</dibcollection>", txt, re.S):
            hdr, body = m.group(1), m.group(2)
            dm = re.search(r'dibres\s*=\s*"([^"]+)"', hdr)
            if not dm:
                continue
            dibres = dm.group(1)
            for it in re.finditer(r"<dibcollectionitem\b([^>]*)>", body):
                cm = re.search(r'coords\s*=\s*"([^"]+)"', it.group(1))
                if cm:
                    add_rect(dib_rects, dibres, cm.group(1))

        for m in re.finditer(r"<alphacollection\b([^>]*)>(.*?)</alphacollection>", txt, re.S):
            hdr, body = m.group(1), m.group(2)
            am = re.search(r'alphares\s*=\s*"([^"]+)"', hdr)
            if not am:
                continue
            alphares = am.group(1)
            for it in re.finditer(r"<alphacollectionitem\b([^>]*)>", body):
                cm = re.search(r'coords\s*=\s*"([^"]+)"', it.group(1))
                if cm:
                    add_rect(alpha_rects, alphares, cm.group(1))

        for m in re.finditer(r"<fontres\b([^>]*)>(.*?)</fontres>", txt, re.S):
            hdr, body = m.group(1), m.group(2)
            dm = re.search(r'dibres\s*=\s*"([^"]+)"', hdr)
            am = re.search(r'alphares\s*=\s*"([^"]+)"', hdr)
            for it in re.finditer(r"<fontchar\b([^>]*)>", body):
                cm = re.search(r'coords\s*=\s*"([^"]+)"', it.group(1))
                if not cm:
                    continue
                if dm:
                    add_rect(dib_rects, dm.group(1), cm.group(1))
                if am:
                    add_rect(alpha_rects, am.group(1), cm.group(1))

    return dib_rects, alpha_rects


def deblock_array(arr: np.ndarray, tmpdir: Path, strength: str = "weak") -> np.ndarray:
    """Optionally suppress 8x8 JPEG block artifacts cleanly using ffmpeg."""
    if not USE_FFMPEG_DEBLOCK:
        return arr
    in_p = tmpdir / "deblock_in.png"
    out_p = tmpdir / "deblock_out.png"
    Image.fromarray(arr).save(in_p)
    vf = (
        f"deblock=filter={strength}:block=8:"
        "alpha=0.06:beta=0.04:gamma=0.04:delta=0.04"
    )
    res = subprocess.run(
        [FFMPEG, "-y", "-v", "error", "-i", str(in_p), "-vf", vf, str(out_p)],
        capture_output=True,
        check=False,
    )
    if res.returncode != 0 or not out_p.exists():
        return arr
    return np.array(Image.open(out_p).convert("RGB"), copy=True)


def magick_upscale_array(
    arr: np.ndarray,
    target_w: int,
    target_h: int,
    tmp_in: Path,
    tmp_out: Path,
    virtual_pixel: str = "Edge",
    unsharp: Optional[str] = None,
) -> np.ndarray:
    """Upscale an RGB uint8 numpy array via ImageMagick EWA LanczosSharp."""
    Image.fromarray(arr).save(tmp_in)
    cmd = [
        MAGICK,
        "-limit", "thread", "1",
        str(tmp_in),
        "-filter", "LanczosSharp",
        "-virtual-pixel", virtual_pixel,
        "-distort", "Resize", f"{target_w}x{target_h}!",
    ]
    if unsharp:
        cmd.extend(["-unsharp", unsharp])
    cmd.extend(["-depth", "8", str(tmp_out)])
    subprocess.run(cmd, check=True)
    return np.array(Image.open(tmp_out).convert("RGB"), copy=True)


def tighten_alpha_mask(arr: np.ndarray, scale: int) -> np.ndarray:
    """Sharpen antialiased alpha cutout rims subtly without binarizing."""
    gray = arr.astype(np.float32) / 255.0
    ramp = 1.45 if scale <= 2 else 1.75
    tight = np.clip((gray - 0.5) * ramp + 0.5, 0.0, 1.0)
    return np.round(tight * 255.0).astype(np.uint8)


def upscale_tile(
    arr: np.ndarray,
    rect: Tuple[int, int, int, int],
    scale: int,
    workdir: Path,
    idx: int,
    is_alpha: bool,
    unsharp: Optional[str],
) -> Tuple[Tuple[int, int, int, int], np.ndarray]:
    """Crop one rect with edge padding, upscale via EWA LanczosSharp, and crop core."""
    h, w, _ = arr.shape
    x0, y0, x1, y1 = rect
    x0c = max(0, min(w, x0))
    y0c = max(0, min(h, y0))
    x1c = max(x0c + 1, min(w, x1))
    y1c = max(y0c + 1, min(h, y1))

    tile = arr[y0c:y1c, x0c:x1c]
    th, tw, _ = tile.shape
    pad = TILE_PAD
    padded = np.pad(tile, ((pad, pad), (pad, pad), (0, 0)), mode="edge")
    ph, pw, _ = padded.shape

    tin = workdir / f"tile_in_{idx}.png"
    tout = workdir / f"tile_out_{idx}.png"
    up_pad = magick_upscale_array(
        padded,
        pw * scale,
        ph * scale,
        tin,
        tout,
        virtual_pixel="Edge",
        unsharp=unsharp,
    )
    ps = pad * scale
    core = up_pad[ps : ps + th * scale, ps : ps + tw * scale]
    if is_alpha:
        core = tighten_alpha_mask(core, scale)
    return (x0c, y0c, x1c, y1c), core


def process_tiled_sheet(
    src_path: Path,
    dst_path: Path,
    rects: List[Tuple[int, int, int, int]],
    scale: int,
    is_alpha: bool,
    pool: ThreadPoolExecutor,
) -> None:
    """Upscale a sprite or alpha atlas while isolating every rect to prevent bleed."""
    src_arr = np.asarray(Image.open(src_path).convert("RGB"))
    h, w, _ = src_arr.shape
    is_font = "fonts" in src_path.name.lower()
    if is_alpha:
        unsharp = None
    elif is_font:
        unsharp = "0x0.90+0.60+0.02" if scale <= 2 else "0x1.05+0.72+0.02"
    else:
        unsharp = "0x0.70+0.42+0.02" if scale <= 2 else "0x0.85+0.50+0.02"

    with tempfile.TemporaryDirectory(prefix="al_tiles_") as td:
        workdir = Path(td)
        bg_in = workdir / "full_in.png"
        bg_out = workdir / "full_out.png"
        out_arr = magick_upscale_array(
            src_arr, w * scale, h * scale, bg_in, bg_out,
            virtual_pixel="Edge", unsharp=unsharp,
        )
        if is_alpha:
            out_arr = tighten_alpha_mask(out_arr, scale)

        futures = [
            pool.submit(upscale_tile, src_arr, rect, scale, workdir, i, is_alpha, unsharp)
            for i, rect in enumerate(rects)
        ]
        wait(futures)
        for fut in futures:
            (x0, y0, x1, y1), core = fut.result()
            out_arr[y0 * scale : y1 * scale, x0 * scale : x1 * scale] = core

    Image.fromarray(out_arr).save(dst_path, format="TGA", compression="tga_rle")


def process_background_sheet(
    src_path: Path,
    dst_path: Path,
    rects: List[Tuple[int, int, int, int]],
    scale: int,
    pool: ThreadPoolExecutor,
) -> None:
    """Deblock and upscale the Set3 background sheet, then re-composite sprite tiles."""
    src_arr = np.asarray(Image.open(src_path).convert("RGB"))
    h, w, _ = src_arr.shape
    bg_unsharp = "0x0.60+0.35+0.02" if scale <= 2 else "0x0.75+0.45+0.02"
    tile_unsharp = "0x0.92+0.62+0.02" if scale <= 2 else "0x1.10+0.75+0.02"

    with tempfile.TemporaryDirectory(prefix="al_bg_") as td:
        workdir = Path(td)
        clean_bg = deblock_array(src_arr, workdir, strength="weak")
        bg_in = workdir / "bg_in.png"
        bg_out = workdir / "bg_out.png"
        out_arr = magick_upscale_array(
            clean_bg, w * scale, h * scale, bg_in, bg_out,
            virtual_pixel="Edge", unsharp=bg_unsharp,
        )

        # Keep button tiles, captions, and time well isolated and crisp.
        futures = [
            pool.submit(upscale_tile, clean_bg, rect, scale, workdir, i, False, tile_unsharp)
            for i, rect in enumerate(rects)
        ]
        wait(futures)
        for fut in futures:
            (x0, y0, x1, y1), core = fut.result()
            out_arr[y0 * scale : y1 * scale, x0 * scale : x1 * scale] = core

    Image.fromarray(out_arr).save(dst_path, format="TGA", compression="tga_rle")


def process_whole_image(
    src_path: Path,
    dst_path: Path,
    scale: int,
    is_alpha: bool = False,
    additive_glow: bool = False,
    deblock: bool = False,
) -> None:
    """Deterministically upscale standalone TGA, JPG, or BMP images."""
    src_arr = np.asarray(Image.open(src_path).convert("RGB"))
    h, w, _ = src_arr.shape
    if is_alpha:
        unsharp = None
    elif additive_glow:
        unsharp = "0x0.45+0.25+0.02"
    elif scale <= 2:
        unsharp = "0x0.65+0.38+0.02"
    else:
        unsharp = "0x0.80+0.45+0.02"

    with tempfile.TemporaryDirectory(prefix="al_img_") as td:
        workdir = Path(td)
        work_arr = deblock_array(src_arr, workdir, strength="weak") if deblock else src_arr
        tin = workdir / "img_in.png"
        tout = workdir / "img_out.png"
        out_arr = magick_upscale_array(
            work_arr, w * scale, h * scale, tin, tout,
            virtual_pixel=("Black" if additive_glow else "Edge"),
            unsharp=unsharp,
        )
        if is_alpha:
            out_arr = tighten_alpha_mask(out_arr, scale)

    ext = dst_path.suffix.lower()
    im = Image.fromarray(out_arr)
    if ext == ".tga":
        im.save(dst_path, format="TGA", compression="tga_rle")
    elif ext in (".jpg", ".jpeg"):
        im.save(dst_path, format="JPEG", quality=95, subsampling=0, optimize=True)
    elif ext == ".bmp":
        im.save(dst_path, format="BMP")
    else:
        im.save(dst_path)


def build_pack(src_root: Path, dst_root: Path, scale: int, jobs: int) -> None:
    """Create a complete, self-contained HD asset pack at dst_root."""
    if not Path(MAGICK).exists():
        raise FileNotFoundError(f"ImageMagick not found at {MAGICK}")

    print(f"Building {scale}x pack: {src_root} -> {dst_root}")
    dst_root.mkdir(parents=True, exist_ok=True)

    for static_dir in ("fpl", "sound"):
        s = src_root / static_dir
        d = dst_root / static_dir
        if s.is_dir():
            if d.exists():
                shutil.rmtree(d)
            shutil.copytree(s, d)

    lang_rc = src_root / "languages.rc"
    if lang_rc.is_file():
        shutil.copy2(lang_rc, dst_root / "languages.rc")

    src_hints = src_root / "hints"
    dst_hints = dst_root / "hints"
    if src_hints.is_dir():
        dst_hints.mkdir(parents=True, exist_ok=True)
        for item in sorted(src_hints.iterdir()):
            if not item.is_file():
                continue
            ext = item.suffix.lower()
            if ext in (".jpg", ".jpeg", ".bmp"):
                # Upscale small hint pictures at least 4x so mobile HD dialogs stay crisp.
                process_whole_image(
                    item,
                    dst_hints / item.name,
                    scale=max(scale, 4),
                    deblock=(ext in (".jpg", ".jpeg")),
                )
            else:
                shutil.copy2(item, dst_hints / item.name)

    src_res = src_root / "resources"
    dst_res = dst_root / "resources"
    dst_res.mkdir(parents=True, exist_ok=True)

    dib_rects, alpha_rects = parse_als_rects(src_res)

    with ThreadPoolExecutor(max_workers=max(1, jobs)) as pool:
        whole_tasks = []
        for item in sorted(src_res.iterdir()):
            if not item.is_file():
                continue
            name_l = item.name.lower()
            dst_item = dst_res / item.name
            ext = item.suffix.lower()

            if ext == ".als":
                shutil.copy2(item, dst_item)
            elif name_l == "bluestar_set3_background.tga":
                rects = dib_rects.get(name_l, [])
                process_background_sheet(item, dst_item, rects, scale, pool)
            elif name_l in dib_rects:
                process_tiled_sheet(item, dst_item, dib_rects[name_l], scale, False, pool)
            elif name_l in alpha_rects:
                process_tiled_sheet(item, dst_item, alpha_rects[name_l], scale, True, pool)
            elif ext == ".tga":
                is_alpha = "_a.tga" in name_l or "alphas" in name_l or "_a_" in name_l
                glow = any(k in name_l for k in ("glitzern", "glowstill", "particle"))
                whole_tasks.append(
                    pool.submit(process_whole_image, item, dst_item, scale, is_alpha, glow, False)
                )
            elif ext in (".jpg", ".jpeg"):
                whole_tasks.append(
                    pool.submit(process_whole_image, item, dst_item, scale, False, False, True)
                )
            else:
                shutil.copy2(item, dst_item)

        for fut in whole_tasks:
            fut.result()

    print(f"Finished {scale}x pack at {dst_root}")


def main() -> int:
    repo_root = Path(__file__).resolve().parent.parent
    parser = argparse.ArgumentParser(description="Build deterministic 2x/4x HD asset packs.")
    parser.add_argument("--src", type=Path, default=repo_root / "assets" / "original")
    parser.add_argument("--scales", type=int, nargs="+", default=[2, 4])
    parser.add_argument("--jobs", type=int, default=8)
    args = parser.parse_args()

    src_root = args.src.resolve()
    if not (src_root / "resources").is_dir():
        raise FileNotFoundError(f"Missing original assets resources dir under {src_root}")

    for scale in args.scales:
        if scale not in (2, 4):
            raise ValueError(f"Supported scales are 2 and 4; got {scale}")
        dst_root = src_root.parent / f"hd_{scale}x"
        build_pack(src_root, dst_root, scale, args.jobs)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
