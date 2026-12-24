#!/usr/bin/env python3
"""Generate painterly 32-bit Gothic Laboratory backdrops (1280x672) and Cover Art (1280x720) for Frank 'N' Stein Ultimate."""
import math
import os
import random
from PIL import Image, ImageDraw, ImageFilter

BG_DIR = "/home/dave/cpp_projects/FrankNSteinUltimate/assets/backgrounds"
os.makedirs(BG_DIR, exist_ok=True)

def add_glow(base, cx, cy, rad, col, alpha=140):
    ov = Image.new("RGBA", base.size, (0, 0, 0, 0))
    d = ImageDraw.Draw(ov)
    for r in range(rad, 4, -max(4, rad // 18)):
        t = 1.0 - (r / float(rad))
        a = int(alpha * (t ** 1.8))
        d.ellipse([cx - r, cy - r, cx + r, cy + r], fill=col + (a,))
    return Image.alpha_composite(base, ov)

def draw_stone_wall(W, H, top_col, bot_col, seed=42):
    rng = random.Random(seed)
    im = Image.new("RGBA", (W, H), (0, 0, 0, 255))
    d = ImageDraw.Draw(im)
    for y in range(H):
        t = y / float(H - 1)
        r = int(top_col[0] * (1 - t) + bot_col[0] * t)
        g = int(top_col[1] * (1 - t) + bot_col[1] * t)
        b = int(top_col[2] * (1 - t) + bot_col[2] * t)
        d.line([(0, y), (W, y)], fill=(r, g, b, 255))
    # Subtle Gothic ashlar stone blocks
    bh = 42
    for row in range(0, H, bh):
        off = 44 if ((row // bh) % 2 == 1) else 0
        for x in range(-44, W + 44, 88):
            bx = x + off
            jit = rng.randint(-6, 6)
            col = (max(0, min(255, top_col[0] + jit + 6)),
                   max(0, min(255, top_col[1] + jit + 6)),
                   max(0, min(255, top_col[2] + jit + 8)), 55)
            d.rectangle([bx + 2, row + 2, bx + 86, row + bh - 2], fill=col, outline=(8, 10, 18, 90), width=2)
    return im

def make_bg_dungeon():
    W, H = 1280, 672
    im = draw_stone_wall(W, H, (18, 24, 38), (10, 12, 22), seed=101)
    d = ImageDraw.Draw(im)
    # 3 Tall Gothic arched storm windows with moonlight & distant lightning
    for wx in (220, 640, 1060):
        d.pieslice([wx - 88, 56, wx + 88, 232], 180, 360, fill=(28, 46, 76, 255), outline=(12, 14, 24, 255), width=6)
        d.rectangle([wx - 88, 144, wx + 88, 430], fill=(24, 40, 68, 255), outline=(12, 14, 24, 255), width=6)
        # Storm clouds & moon
        if wx == 640:
            d.ellipse([wx - 34, 108, wx + 34, 176], fill=(175, 205, 235, 185))
        # Gothic stone mullions
        d.line([(wx, 56), (wx, 430)], fill=(14, 18, 30, 255), width=8)
        for my in (180, 270, 360):
            d.line([(wx - 88, my), (wx + 88, my)], fill=(14, 18, 30, 255), width=6)
        im = add_glow(im, wx, 210, 170, (92, 145, 220), 65)
        d = ImageDraw.Draw(im)
    # Hanging iron chains
    for cx in (96, 430, 850, 1184):
        for cy in range(0, 360, 18):
            d.ellipse([cx - 5, cy, cx + 5, cy + 16], outline=(48, 54, 72, 185), width=3)
    im.filter(ImageFilter.GaussianBlur(0.8)).convert("RGB").save(os.path.join(BG_DIR, "bg_dungeon.png"))

def make_bg_tesla():
    W, H = 1280, 672
    im = draw_stone_wall(W, H, (14, 28, 36), (8, 14, 22), seed=202)
    d = ImageDraw.Draw(im)
    # Giant riveted iron arches & vertical copper Tesla columns
    for px in (180, 500, 780, 1100):
        d.rectangle([px - 22, 0, px + 22, H], fill=(26, 36, 48, 220), outline=(10, 14, 20, 255), width=4)
        for ry in range(30, H, 48):
            d.ellipse([px - 14, ry - 4, px - 6, ry + 4], fill=(64, 86, 106, 200))
            d.ellipse([px + 6, ry - 4, px + 14, ry + 4], fill=(64, 86, 106, 200))
    # Distant humming Tesla coils
    for cx in (340, 940):
        d.rectangle([cx - 16, 180, cx + 16, 560], fill=(78, 52, 34, 210), outline=(22, 14, 10, 255), width=3)
        for ry in range(210, 520, 22):
            d.line([(cx - 24, ry), (cx + 24, ry)], fill=(138, 92, 52, 220), width=5)
        d.ellipse([cx - 38, 130, cx + 38, 198], fill=(72, 212, 196, 190), outline=(28, 88, 92, 255), width=4)
        im = add_glow(im, cx, 164, 190, (54, 228, 196), 85)
        d = ImageDraw.Draw(im)
    im.filter(ImageFilter.GaussianBlur(0.8)).convert("RGB").save(os.path.join(BG_DIR, "bg_tesla.png"))

def make_bg_catacombs():
    W, H = 1280, 672
    im = draw_stone_wall(W, H, (28, 22, 26), (14, 10, 14), seed=303)
    d = ImageDraw.Draw(im)
    # Recessed stone crypt arches & distant warm torchlight
    for ax in (210, 640, 1070):
        d.pieslice([ax - 115, 90, ax + 115, 320], 180, 360, fill=(14, 10, 16, 235), outline=(44, 36, 42, 255), width=8)
        d.rectangle([ax - 115, 205, ax + 115, 590], fill=(14, 10, 16, 235), outline=(44, 36, 42, 255), width=8)
        # Iron grate bars inside crypt
        for gx in range(ax - 84, ax + 90, 28):
            d.line([(gx, 140), (gx, 580)], fill=(34, 30, 38, 215), width=5)
    # Warm flickering torch sconces between arches
    for tx in (425, 855):
        d.rectangle([tx - 6, 220, tx + 6, 268], fill=(82, 62, 42, 255))
        d.ellipse([tx - 12, 194, tx + 12, 226], fill=(255, 174, 58, 230))
        im = add_glow(im, tx, 208, 160, (245, 138, 42), 95)
        d = ImageDraw.Draw(im)
    im.filter(ImageFilter.GaussianBlur(0.8)).convert("RGB").save(os.path.join(BG_DIR, "bg_catacombs.png"))

def make_cover_ultimate():
    """Dramatic 1280x720 Gothic Laboratory Title Screen with Professor Stein, Monster, Tesla Lightning & Storm Moon."""
    W, H = 1280, 720
    im = draw_stone_wall(W, H, (16, 24, 42), (8, 10, 20), seed=777)
    d = ImageDraw.Draw(im)

    # Massive central arched cathedral storm window
    wx = 640
    d.pieslice([wx - 220, 40, wx + 220, 480], 180, 360, fill=(26, 48, 86, 255), outline=(12, 14, 24, 255), width=10)
    d.rectangle([wx - 220, 260, wx + 220, 560], fill=(20, 36, 68, 255), outline=(12, 14, 24, 255), width=10)
    # Full storm moon
    d.ellipse([wx - 92, 128, wx + 92, 312], fill=(214, 234, 252, 225))
    im = add_glow(im, wx, 220, 280, (112, 185, 255), 95)
    d = ImageDraw.Draw(im)
    # Window mullions
    d.line([(wx, 40), (wx, 560)], fill=(12, 16, 28, 255), width=10)
    d.line([(wx - 110, 82), (wx - 110, 560)], fill=(12, 16, 28, 255), width=6)
    d.line([(wx + 110, 82), (wx + 110, 560)], fill=(12, 16, 28, 255), width=6)
    for my in (220, 360, 480):
        d.line([(wx - 220, my), (wx + 220, my)], fill=(12, 16, 28, 255), width=8)

    # Twin giant foreground Tesla coils
    for cx in (210, 1070):
        d.rectangle([cx - 26, 170, cx + 26, 560], fill=(164, 102, 48, 255), outline=(36, 20, 10, 255), width=5)
        for ry in range(195, 535, 26):
            d.line([(cx - 38, ry), (cx + 38, ry)], fill=(238, 186, 102, 255), width=7)
        d.ellipse([cx - 52, 106, cx + 52, 186], fill=(116, 248, 236, 240), outline=(28, 104, 118, 255), width=6)
        im = add_glow(im, cx, 146, 200, (74, 252, 188), 115)
        d = ImageDraw.Draw(im)

    # Crackling emerald-cyan lightning bolts arcing across the lab!
    bolts = [
        [(210, 146), (340, 182), (440, 150), (540, 210), (640, 185)],
        [(1070, 146), (940, 195), (840, 156), (740, 214), (640, 185)],
        [(640, 185), (618, 265), (656, 330), (636, 400)],
    ]
    for pts in bolts:
        d.line(pts, fill=(64, 248, 188, 150), width=16)
        d.line(pts, fill=(185, 255, 236, 245), width=6)

    # Composite high-res Professor Stein (left) and Awakening Monster (center-right) from our 4x sprites!
    spr_dir = "/home/dave/cpp_projects/FrankNSteinUltimate/assets/sprites"
    prof_p = os.path.join(spr_dir, "prof_jump_r.png")
    mon_p  = os.path.join(spr_dir, "monster_1.png")
    if os.path.exists(prof_p):
        prof = Image.open(prof_p).convert("RGBA").resize((240, 240), Image.Resampling.LANCZOS)
        im.alpha_composite(prof, (280, 310))
    if os.path.exists(mon_p):
        mon = Image.open(mon_p).convert("RGBA").resize((220, 294), Image.Resampling.LANCZOS)
        im = add_glow(im, 820, 410, 180, (92, 255, 132), 110)
        im.alpha_composite(mon, (710, 268))

    # Vignette bottom fade for crisp title UI
    d = ImageDraw.Draw(im)
    for y in range(500, H):
        a = int(215 * ((y - 500) / float(H - 500)))
        d.line([(0, y), (W, y)], fill=(6, 8, 18, a))

    im.convert("RGB").save(os.path.join(BG_DIR, "cover_ultimate.png"))

if __name__ == "__main__":
    make_bg_dungeon()
    make_bg_tesla()
    make_bg_catacombs()
    make_cover_ultimate()
    print("Generated bg_dungeon.png, bg_tesla.png, bg_catacombs.png, and cover_ultimate.png!")
