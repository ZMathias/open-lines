#!/usr/bin/env python3
"""Build hints/magnet.bmp for every asset pack.

The original game shipped no Magnet hint picture (the Magnet joker was added to
the clone later), so the hint window had to fall back to the in-game sprite on
a dark panel. This script makes a matching picture from existing game art only:
the bevelled grey tile of joker.bmp with its ball replaced by a smooth
gradient, and the magnet sprite from bluestar_set3_balls.tga on top of it.
No generated imagery is used.
"""
from pathlib import Path
from PIL import Image

ROOT = Path(__file__).resolve().parent.parent
PACKS = {"original": 1, "hd_2x": 2, "hd_4x": 4}
# Magnet cell in bluestar_set3_balls.tga, original-resolution pixels.
CELL = (240, 480, 320, 560)


def lerp(a, b, t):
    return a + (b - a) * t


def clean_tile(joker: Image.Image, k: int) -> Image.Image:
    """Joker tile with the ball area replaced by a bilinear gradient."""
    size = joker.width
    tile = joker.convert("RGB")
    px = tile.load()
    lo, hi = 4 * k, size - 1 - 4 * k
    corners = [px[lo, lo], px[hi, lo], px[lo, hi], px[hi, hi]]
    inset = 3 * k
    for y in range(inset, size - inset):
        ty = min(max((y - lo) / (hi - lo), 0.0), 1.0)
        for x in range(inset, size - inset):
            tx = min(max((x - lo) / (hi - lo), 0.0), 1.0)
            px[x, y] = tuple(
                round(lerp(lerp(corners[0][c], corners[1][c], tx),
                           lerp(corners[2][c], corners[3][c], tx), ty))
                for c in range(3))
    return tile


def magnet_sprite(pack: str, k: int, target: int) -> Image.Image:
    balls = Image.open(ROOT / "assets" / pack / "resources" / "bluestar_set3_balls.tga").convert("RGB")
    cell = balls.crop(tuple(v * k for v in CELL))
    bg = cell.getpixel((2 * k, 2 * k))
    rgba = Image.new("RGBA", cell.size)
    src, dst = cell.load(), rgba.load()
    for y in range(cell.height):
        for x in range(cell.width):
            r, g, b = src[x, y]
            dist = max(abs(r - bg[0]), abs(g - bg[1]), abs(b - bg[2]))
            alpha = min(255, max(0, (dist - 6) * 255 // 40))
            dst[x, y] = (r, g, b, alpha)
    return rgba.resize((target, target), Image.LANCZOS)


def main() -> None:
    for pack, k in PACKS.items():
        hints = ROOT / "assets" / pack / "hints"
        joker = next(hints.glob("joker.*"))
        tile = clean_tile(Image.open(joker), k).convert("RGBA")
        size = tile.width
        target = round(size * 0.80)
        spr = magnet_sprite(pack, k, target)
        off = (size - target) // 2
        tile.alpha_composite(spr, (off, off))
        out = tile.convert("RGB")
        if pack == "original":
            out = out.quantize(256, dither=Image.NONE)
        out.save(hints / "magnet.bmp")
        print("wrote", hints / "magnet.bmp", out.size, out.mode)


if __name__ == "__main__":
    main()
