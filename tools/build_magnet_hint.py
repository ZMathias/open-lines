#!/usr/bin/env python3
"""Build hints/magnet.bmp for every asset pack.

The original game shipped no Magnet hint picture (the Magnet joker was added to
the clone later), so the hint window had to fall back to the in-game sprite on
a dark panel. This script makes a matching picture from existing game art only:
the bevelled grey tile of the hint card with its interior replaced by a smooth
gradient, and the magnet sprite (plus its .als alpha mask) on top of it.
No generated imagery is used.
"""
from pathlib import Path
from PIL import Image

ROOT = Path(__file__).resolve().parent.parent
# Output (tile_size, source_pack, source_k) per asset pack.
PACKS = {
    "original": (48, "original", 1),
    "hd_2x": (320, "hd_4x", 4),
    "hd_4x": (384, "hd_4x", 4),
}
# Magnet RGB and alpha rects in bluestar_set3_{balls,alphas}.tga, original pixels.
BALL_CELL = (240, 480, 320, 560)
ALPHA_CELL = (240, 80, 320, 160)


def lerp(a: float, b: float, t: float) -> float:
    return a + (b - a) * t


def find_tile_source(hints: Path) -> Image.Image:
    for pattern in ("joker.*", "magnet.*"):
        matches = sorted(hints.glob(pattern))
        if matches:
            return Image.open(matches[0])
    raise FileNotFoundError(f"Neither joker.* nor magnet.* found in {hints}")


def clean_tile(src: Image.Image, target_size: int) -> Image.Image:
    """Resize bevelled hint tile cleanly and fill interior with a bilinear gradient."""
    tile = src.convert("RGB")
    if tile.width != target_size or tile.height != target_size:
        tile = tile.resize((target_size, target_size), Image.LANCZOS)
    px = tile.load()
    inset = max(3, round(target_size * (3.0 / 48.0)))
    lo, hi = inset, target_size - 1 - inset
    corners = [px[lo, lo], px[hi, lo], px[lo, hi], px[hi, hi]]
    for y in range(inset, target_size - inset):
        ty = (y - lo) / (hi - lo)
        for x in range(inset, target_size - inset):
            tx = (x - lo) / (hi - lo)
            px[x, y] = tuple(
                round(lerp(lerp(corners[0][c], corners[1][c], tx),
                           lerp(corners[2][c], corners[3][c], tx), ty))
                for c in range(3))
    return tile


def magnet_sprite(pack: str, k: int, target: int) -> Image.Image:
    res = ROOT / "assets" / pack / "resources"
    balls = Image.open(res / "bluestar_set3_balls.tga").convert("RGB")
    cell = balls.crop(tuple(v * k for v in BALL_CELL)).convert("RGBA")
    alphas_path = res / "bluestar_set3_alphas.tga"
    if alphas_path.is_file():
        alphas = Image.open(alphas_path).convert("L")
        cell.putalpha(alphas.crop(tuple(v * k for v in ALPHA_CELL)))
    else:
        bg = cell.getpixel((2 * k, 2 * k))
        src = cell.load()
        for y in range(cell.height):
            for x in range(cell.width):
                r, g, b, _ = src[x, y]
                dist = max(abs(r - bg[0]), abs(g - bg[1]), abs(b - bg[2]))
                alpha = min(255, max(0, (dist - 6) * 255 // 40))
                src[x, y] = (r, g, b, alpha)
    return cell.resize((target, target), Image.LANCZOS)


def main() -> None:
    hd4_tile = find_tile_source(ROOT / "assets" / "hd_4x" / "hints")
    for pack, (size, src_pack, src_k) in PACKS.items():
        hints = ROOT / "assets" / pack / "hints"
        tile_src = hd4_tile if pack in ("hd_2x", "hd_4x") else find_tile_source(hints)
        tile = clean_tile(tile_src, size).convert("RGBA")
        target = round(size * 0.80)
        spr = magnet_sprite(src_pack, src_k, target)
        off = (size - target) // 2
        tile.alpha_composite(spr, (off, off))
        out = tile.convert("RGB")
        if pack == "original":
            out = out.quantize(256, dither=Image.NONE)
        out.save(hints / "magnet.bmp")
        print("wrote", hints / "magnet.bmp", out.size, out.mode)


if __name__ == "__main__":
    main()
