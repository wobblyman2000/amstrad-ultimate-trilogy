#!/usr/bin/env python3
"""Generate upgraded open-chasm gap cutout, 4-frame spinning coins, and danger cracking Terraductile egg."""
import math
import os
from PIL import Image, ImageDraw, ImageFilter

BASE = "/home/dave/cpp_projects/QuackAJackUltimate/assets"
TILE_DIR = os.path.join(BASE, "tiles")
SPR_DIR = os.path.join(BASE, "sprites")
os.makedirs(TILE_DIR, exist_ok=True)
os.makedirs(SPR_DIR, exist_ok=True)

S = 256  # 4x supersampling -> 64x64 Lanczos

def down(img):
    return img.resize((64, 64), Image.Resampling.LANCZOS)

def make_open_chasm_gap():
    """Transparent center cutout with recessed inner shadow & crumbling stone rim."""
    img = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)

    # Outer recessed shadow rim (lets center stay 100% open to show the chasm backdrop!)
    for i in range(28):
        a = int(175 * (1.0 - i / 28.0) ** 1.6)
        d.rectangle([i, i, S - 1 - i, S - 1 - i], outline=(4, 3, 10, a), width=2)

    # Subtle crumbling beveled stone lip along the very outer 10px edge
    lip_col = (58, 52, 74, 215)
    hi_col = (112, 104, 136, 170)
    sh_col = (20, 16, 30, 235)
    d.rectangle([0, 0, S - 1, 9], fill=lip_col)
    d.rectangle([0, S - 10, S - 1, S - 1], fill=sh_col)
    d.rectangle([0, 0, 9, S - 1], fill=lip_col)
    d.rectangle([S - 10, 0, S - 1, S - 1], fill=sh_col)
    d.line([0, 1, S - 1, 1], fill=hi_col, width=3)
    d.line([1, 0, 1, S - 1], fill=hi_col, width=3)

    # Irregular chipped notches around the rim so it looks organically fractured
    notches = [
        (36, 0, 58, 12), (118, 0, 148, 14), (194, 0, 220, 11),
        (24, S - 12, 54, S), (144, S - 13, 178, S),
        (0, 62, 12, 92), (0, 166, 13, 198),
        (S - 12, 46, S, 82), (S - 13, 152, S, 188),
    ]
    for box in notches:
        d.rectangle(box, fill=(0, 0, 0, 0))

    # Corner stone debris chips
    for cx, cy in [(14, 14), (S - 16, 14), (14, S - 16), (S - 16, S - 16)]:
        d.ellipse([cx - 6, cy - 6, cx + 6, cy + 6], fill=(42, 38, 58, 190))

    down(img).save(os.path.join(TILE_DIR, "gap_tile.png"))

def make_spinning_coins():
    """4-frame 3D spinning gold coin stack with specular glint."""
    widths = [1.0, 0.72, 0.34, 0.72]
    glints = [0.25, 0.55, 0.50, 0.80]
    for f, (wf, gx) in enumerate(zip(widths, glints)):
        img = Image.new("RGBA", (S, S), (0, 0, 0, 0))
        d = ImageDraw.Draw(img)

        # Ground contact shadow
        d.ellipse([66, 200, 190, 232], fill=(0, 0, 0, 95))

        cx, cy = 128, 124
        rx = max(14, int(68 * wf))
        ry = 76
        thick = int(16 * (1.0 - wf * 0.45))

        # Coin rim (3D thickness edge)
        d.ellipse([cx - rx + thick, cy - ry, cx + rx + thick, cy + ry],
                  fill=(182, 122, 16, 255), outline=(92, 54, 6, 255), width=5)
        # Front gold face
        d.ellipse([cx - rx, cy - ry, cx + rx, cy + ry],
                  fill=(252, 206, 48, 255), outline=(128, 78, 10, 255), width=5)
        # Inner stamped ring
        irx = max(6, int(rx * 0.72))
        iry = int(ry * 0.72)
        d.ellipse([cx - irx, cy - iry, cx + irx, cy + iry],
                  fill=(235, 176, 28, 255), outline=(255, 238, 128, 255), width=4)
        # Stamped duck-crown emblem in center
        if wf > 0.45:
            ew = max(6, int(22 * wf))
            d.polygon([
                (cx - ew, cy + 16), (cx - ew, cy - 12), (cx - ew // 2, cy + 2),
                (cx, cy - 22), (cx + ew // 2, cy + 2), (cx + ew, cy - 12), (cx + ew, cy + 16)
            ], fill=(255, 242, 145, 255))

        # Specular shine streak
        sx = int(cx - rx + (2 * rx) * gx)
        d.line([sx - 10, cy - ry + 18, sx + 12, cy + ry - 18], fill=(255, 255, 220, 175), width=10)

        # Sparkle star on frames 0 and 2
        if f in (0, 2):
            px, py = (182, 62) if f == 0 else (78, 70)
            d.line([px - 18, py, px + 18, py], fill=(255, 255, 230, 240), width=5)
            d.line([px, py - 18, px, py + 18], fill=(255, 255, 230, 240), width=5)
            d.ellipse([px - 6, py - 6, px + 6, py + 6], fill=(255, 255, 255, 255))

        down(img).save(os.path.join(SPR_DIR, f"coins_{f}.png"))

def make_danger_eggs():
    """2-frame cracking, glowing crimson-hot Terraductile egg for low-timer warning."""
    for f in range(2):
        img = Image.new("RGBA", (S, S), (0, 0, 0, 0))
        d = ImageDraw.Draw(img)

        # Shadow
        d.ellipse([60, 206, 196, 238], fill=(0, 0, 0, 105))

        # Egg body (wobbles slightly between frame 0 and 1)
        ox = -6 if f == 0 else 6
        base_col = (242, 92, 68, 255) if f == 0 else (255, 134, 72, 255)
        hi_col = (255, 196, 152, 255)
        d.ellipse([58 + ox, 34, 198 + ox, 218], fill=base_col, outline=(88, 18, 18, 255), width=7)
        d.ellipse([78 + ox, 52, 134 + ox, 118], fill=hi_col)

        # Dark spots on shell
        for sx, sy, sr in [(152, 82, 14), (164, 148, 16), (92, 162, 13)]:
            d.ellipse([sx + ox - sr, sy - sr, sx + ox + sr, sy + sr], fill=(168, 36, 28, 220))

        # Glowing lava-yellow jagged crack splitting the egg!
        crack = [
            (74 + ox, 126), (104 + ox, 112), (124 + ox, 136),
            (150 + ox, 114), (178 + ox, 134), (192 + ox, 122)
        ]
        d.line(crack, fill=(45, 6, 8, 255), width=14)
        d.line(crack, fill=(255, 238, 110, 255), width=7)

        # Peeking glowing Terraductile eyes inside the crack on frame 1!
        if f == 1:
            d.ellipse([106 + ox, 118, 120 + ox, 130], fill=(255, 255, 210, 255))
            d.ellipse([136 + ox, 118, 150 + ox, 130], fill=(255, 255, 210, 255))

        down(img).save(os.path.join(SPR_DIR, f"egg_danger_{f}.png"))

if __name__ == "__main__":
    make_open_chasm_gap()
    make_spinning_coins()
    make_danger_eggs()
    print("Generated open chasm gap_tile.png, coins_0..3.png, and egg_danger_0..1.png")
