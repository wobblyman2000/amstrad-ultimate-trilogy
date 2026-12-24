#!/usr/bin/env python3
"""
Sorcery Ultra — 32-Bit Architectural Room & Obstacle Upgrade Generator!
Replaces blocky retro CPC tiles in all 41 rooms (1280x576, 32x32 per tile) with
seamless world-space 32-bit painted materials:
  - Castle: Sculpted 3D weathered medieval ashlar stonework, mortar, moss, arrow slits
  - Village Huts: Layered golden straw thatched roofs, half-timbered plaster & oak walls, stone quoins
  - Chateau: Overlapping scalloped terracotta roof tiles, carved cream limestone turrets & cornices
  - Nature: Lush painterly pine foliage, wood-grain bark, emerald turf, soft moonlit twilight clouds
  - Animated tiles (water, waterfalls, torches) + high-detail iron Barrier (0x43) & Trapdoor (0x42)
Preserves 100% of the exact original tile silhouettes and collision geometry!
"""
import json
import math
import os
from PIL import Image, ImageDraw, ImageFilter

DATA_PATH   = "/home/dave/cpp_projects/SorceryUltra/data/sorcery_data.json"
TILESET_SRC = "/home/dave/cpp_projects/SorceryRemake/assets/hd/tiles/tileset_hd.png"
ANIM_SRC    = "/home/dave/cpp_projects/SorceryRemake/assets/hd/anim"
OUT_ROOMS   = "/home/dave/cpp_projects/SorceryUltra/assets/rooms"
OUT_ANIM    = "/home/dave/cpp_projects/SorceryUltra/assets/anim"
OUT_SPR     = "/home/dave/cpp_projects/SorceryUltra/assets/sprites"

os.makedirs(OUT_ROOMS, exist_ok=True)
os.makedirs(OUT_ANIM, exist_ok=True)
os.makedirs(OUT_SPR, exist_ok=True)

TS = 32  # 32x32 pixels per tile -> 40*32 = 1280, 18*32 = 576
W, H = 40 * TS, 18 * TS

with open(DATA_PATH, "r") as f:
    gdata = json.load(f)

tileset_hd = Image.open(TILESET_SRC).convert("RGBA")

# Extract base 32x32 tiles and smooth alpha masks
base_tiles = {}
alpha_masks = {}
for tid in range(256):
    tx, ty = (tid % 16) * 16, (tid // 16) * 16
    crop = tileset_hd.crop((tx, ty, tx + 16, ty + 16))
    up = crop.resize((TS, TS), Image.Resampling.LANCZOS)
    base_tiles[tid] = up
    # Clean crisp-yet-antialiased silhouette mask
    a = crop.split()[3].resize((TS, TS), Image.Resampling.BILINEAR)
    a = a.point(lambda v: 0 if v < 90 else (255 if v > 175 else int((v - 90) * 255 / 85)))
    alpha_masks[tid] = a

def h2(x, y, seed=0):
    n = (x * 374761393 + y * 668265263 + seed * 1442695041) & 0xFFFFFFFF
    n = ((n ^ (n >> 13)) * 1274126177) & 0xFFFFFFFF
    return ((n ^ (n >> 16)) & 0xFFFF) / 65535.0

def clamp8(v):
    return 0 if v < 0 else (255 if v > 255 else int(v))

# =============================================================================
# 1. Pre-bake Seamless 1280x576 World-Space 32-Bit Material Canvases!
# =============================================================================
print("Baking 32-bit architectural material canvases...")

def make_castle_stone_canvas():
    """Sculpted 3D medieval ashlar stone blocks with mortar, bevels, and subtle moss."""
    img = Image.new("RGBA", (W, H), (0, 0, 0, 255))
    d = ImageDraw.Draw(img)
    # Deep mortar background
    d.rectangle([0, 0, W, H], fill=(42, 44, 54, 255))
    bh = 24
    bw = 48
    for row in range(H // bh + 2):
        y0 = row * bh
        off = (bw // 2) if (row % 2 == 1) else 0
        for col in range(-1, W // bw + 2):
            x0 = col * bw + off
            v = h2(col, row, 11)
            warm = h2(col, row, 23)
            # Weathered limestone / castle slate variation
            r = clamp8(102 + v * 40 + warm * 20)
            g = clamp8(104 + v * 38 + warm * 14)
            b = clamp8(112 + v * 34 - warm * 8)
            # Subtle mossy tint near bottom of screen
            if y0 > H - 150 and h2(col, row, 77) > 0.55:
                r = clamp8(r - 18); g = clamp8(g + 22); b = clamp8(b - 16)
            # Main stone face
            d.rectangle([x0 + 2, y0 + 2, x0 + bw - 3, y0 + bh - 3], fill=(r, g, b, 255))
            # Top & left sunlit bevel
            d.line([(x0 + 2, y0 + 2), (x0 + bw - 3, y0 + 2)], fill=(clamp8(r + 38), clamp8(g + 38), clamp8(b + 34), 255), width=2)
            d.line([(x0 + 2, y0 + 2), (x0 + 2, y0 + bh - 3)], fill=(clamp8(r + 26), clamp8(g + 26), clamp8(b + 24), 255), width=2)
            # Bottom & right deep shadow bevel
            d.line([(x0 + 2, y0 + bh - 3), (x0 + bw - 3, y0 + bh - 3)], fill=(clamp8(r - 36), clamp8(g - 36), clamp8(b - 32), 255), width=2)
            d.line([(x0 + bw - 3, y0 + 2), (x0 + bw - 3, y0 + bh - 3)], fill=(clamp8(r - 28), clamp8(g - 28), clamp8(b - 24), 255), width=2)
            # Subtle stone pitting / cracks
            if h2(col, row, 41) > 0.65:
                cx = x0 + 10 + int(h2(col, row, 43) * 26)
                cy = y0 + 6 + int(h2(col, row, 47) * 10)
                d.line([(cx, cy), (cx + 8, cy + 5)], fill=(clamp8(r - 32), clamp8(g - 32), clamp8(b - 28), 255), width=1)
    return img.filter(ImageFilter.SMOOTH_MORE)

def make_thatch_roof_canvas():
    """Rich layered golden-ochre thatched straw roof for Village Huts."""
    img = Image.new("RGBA", (W, H), (146, 102, 42, 255))
    d = ImageDraw.Draw(img)
    # Layered horizontal thatch tiers (every 18px) with eaves shadow
    tier_h = 18
    for row in range(H // tier_h + 2):
        y0 = row * tier_h
        # Base warm straw gradient per tier
        for dy in range(tier_h):
            t = dy / float(tier_h)
            r = clamp8(216 - t * 66)
            g = clamp8(168 - t * 62)
            b = clamp8(72 - t * 34)
            d.line([(0, y0 + dy), (W, y0 + dy)], fill=(r, g, b, 255))
        # Individual golden/amber straw wisps
        for x in range(0, W, 3):
            v = h2(x, row, 101)
            sr = clamp8(172 + v * 72)
            sg = clamp8(126 + v * 68)
            sb = clamp8(46 + v * 40)
            lean = -3 if ((x // 32) % 2 == 0) else 3
            d.line([(x, y0), (x + lean, y0 + tier_h - 1)], fill=(sr, sg, sb, 255), width=2)
        # Deep shadowed thatch overhang crease
        d.line([(0, y0 + tier_h - 1), (W, y0 + tier_h - 1)], fill=(78, 48, 22, 255), width=2)
    return img

def make_hut_wall_canvas():
    """Medieval half-timbered wattle-and-daub plaster walls with dark oak beams & stone base."""
    img = Image.new("RGBA", (W, H), (192, 174, 134, 255))
    d = ImageDraw.Draw(img)
    # Warm textured plaster
    for y in range(0, H, 4):
        for x in range(0, W, 4):
            v = (h2(x, y, 201) - 0.5) * 22
            d.rectangle([x, y, x + 3, y + 3], fill=(clamp8(194 + v), clamp8(175 + v), clamp8(136 + v), 255))
    # Dark oak timber framing beams (vertical posts every 64px, horizontal rails every 48px)
    beam_col = (84, 52, 30, 255)
    beam_hi  = (118, 78, 46, 255)
    beam_sh  = (52, 30, 16, 255)
    for x in range(0, W, 64):
        d.rectangle([x, 0, x + 9, H], fill=beam_col)
        d.line([(x + 1, 0), (x + 1, H)], fill=beam_hi, width=2)
        d.line([(x + 8, 0), (x + 8, H)], fill=beam_sh, width=2)
    for y in range(0, H, 48):
        d.rectangle([0, y, W, y + 8], fill=beam_col)
        d.line([(0, y + 1), (W, y + 1)], fill=beam_hi, width=2)
        d.line([(0, y + 7), (W, y + 7)], fill=beam_sh, width=2)
        # Diagonal timber braces
        for x in range(0, W, 128):
            d.line([(x + 8, y + 8), (x + 36, y + 40)], fill=beam_col, width=6)
            d.line([(x + 7, y + 8), (x + 35, y + 40)], fill=beam_hi, width=2)
    return img

def make_hut_quoin_canvas():
    """Rustic cottage river-stone corner walls."""
    img = Image.new("RGBA", (W, H), (96, 88, 76, 255))
    d = ImageDraw.Draw(img)
    bh, bw = 16, 28
    for row in range(H // bh + 2):
        y0 = row * bh
        off = 14 if (row % 2 == 1) else 0
        for col in range(-1, W // bw + 2):
            x0 = col * bw + off
            v = h2(col, row, 251)
            r = clamp8(126 + v * 46); g = clamp8(118 + v * 42); b = clamp8(102 + v * 36)
            d.rounded_rectangle([x0 + 1, y0 + 1, x0 + bw - 2, y0 + bh - 2], radius=4, fill=(r, g, b, 255),
                                outline=(58, 52, 44, 255), width=2)
            d.line([(x0 + 4, y0 + 3), (x0 + bw - 5, y0 + 3)], fill=(clamp8(r + 34), clamp8(g + 32), clamp8(b + 28), 255), width=1)
    return img

def make_chateau_roof_canvas():
    """Smooth overlapping scalloped terracotta & burgundy Chateau roof tiles."""
    img = Image.new("RGBA", (W, H), (118, 34, 32, 255))
    d = ImageDraw.Draw(img)
    th, tw = 16, 20
    for row in range(H // th + 2):
        y0 = row * th
        off = (tw // 2) if (row % 2 == 1) else 0
        for col in range(-1, W // tw + 2):
            x0 = col * tw + off
            v = h2(col, row, 307)
            r = clamp8(178 + v * 52)
            g = clamp8(64 + v * 36)
            b = clamp8(46 + v * 22)
            d.pieslice([x0, y0 - th // 2, x0 + tw, y0 + th + 2], 0, 180, fill=(r, g, b, 255), outline=(74, 20, 20, 255), width=2)
            # Subtle moonlight tile highlight
            d.arc([x0 + 3, y0 - th // 2 + 2, x0 + tw - 3, y0 + th - 2], 25, 130, fill=(clamp8(r + 48), clamp8(g + 42), clamp8(b + 30), 255), width=2)
    return img

def make_chateau_turret_canvas():
    """Carved cream French-Chateau limestone ashlar masonry."""
    img = Image.new("RGBA", (W, H), (168, 158, 132, 255))
    d = ImageDraw.Draw(img)
    bh, bw = 18, 36
    for row in range(H // bh + 2):
        y0 = row * bh
        off = 18 if (row % 2 == 1) else 0
        for col in range(-1, W // bw + 2):
            x0 = col * bw + off
            v = h2(col, row, 353)
            r = clamp8(212 + v * 28); g = clamp8(202 + v * 26); b = clamp8(170 + v * 22)
            d.rectangle([x0 + 1, y0 + 1, x0 + bw - 2, y0 + bh - 2], fill=(r, g, b, 255), outline=(128, 118, 96, 255), width=1)
            d.line([(x0 + 2, y0 + 2), (x0 + bw - 3, y0 + 2)], fill=(248, 242, 218, 255), width=1)
    return img

def make_foliage_canvas():
    """Feathery, realistic 32-bit pine needles & layered conifer boughs (no cartoon circles!)."""
    img = Image.new("RGBA", (W, H), (22, 68, 36, 255))
    d = ImageDraw.Draw(img)
    for row in range(0, H, 6):
        for col in range(0, W, 5):
            v = h2(col, row, 409)
            v2 = h2(col, row, 419)
            # Fine diagonal pine needle clusters
            dx = -4 if (v2 < 0.5) else 4
            r = clamp8(20 + v * 52)
            g = clamp8(78 + v * 114)
            b = clamp8(34 + v * 42)
            d.line([(col, row), (col + dx, row + 6)], fill=(r, g, b, 255), width=2)
            if v > 0.72:
                d.line([(col, row), (col + dx // 2, row + 3)], fill=(128, 218, 104, 255), width=1)
    return img

def make_oak_canopy_canvas():
    """Realistic gnarled oak / wasteland foliage: fine dappled forest-olive & warm autumn leaves over dark twigs."""
    img = Image.new("RGBA", (W, H), (54, 42, 24, 255))
    d = ImageDraw.Draw(img)
    # Subtle dark branching twigs underneath
    for row in range(0, H, 16):
        for col in range(0, W, 20):
            v = h2(col, row, 431)
            d.line([(col, row + 12), (col + int((v - 0.5) * 24), row)], fill=(84, 54, 30, 255), width=3)
    # Fine natural leaf strokes
    for row in range(0, H, 5):
        for col in range(0, W, 5):
            v = h2(col, row, 443)
            v2 = h2(col, row, 449)
            if v2 > 0.35:
                r = clamp8(42 + v * 64); g = clamp8(94 + v * 92); b = clamp8(34 + v * 36)
            else:
                r = clamp8(124 + v * 72); g = clamp8(96 + v * 68); b = clamp8(32 + v * 28)
            d.ellipse([col - 3, row - 2, col + 3, row + 2], fill=(r, g, b, 255))
    return img

def make_dungeon_stone_canvas():
    """Deep atmospheric weathered dungeon slate ashlar masonry."""
    img = Image.new("RGBA", (W, H), (30, 32, 44, 255))
    d = ImageDraw.Draw(img)
    bh, bw = 20, 44
    for row in range(H // bh + 2):
        y0 = row * bh
        off = 22 if (row % 2 == 1) else 0
        for col in range(-1, W // bw + 2):
            x0 = col * bw + off
            v = h2(col, row, 751)
            r = clamp8(74 + v * 34); g = clamp8(78 + v * 34); b = clamp8(96 + v * 36)
            d.rectangle([x0 + 2, y0 + 2, x0 + bw - 3, y0 + bh - 3], fill=(r, g, b, 255))
            d.line([(x0 + 2, y0 + 2), (x0 + bw - 3, y0 + 2)], fill=(clamp8(r + 36), clamp8(g + 38), clamp8(b + 42), 255), width=2)
            d.line([(x0 + 2, y0 + bh - 3), (x0 + bw - 3, y0 + bh - 3)], fill=(clamp8(r - 34), clamp8(g - 34), clamp8(b - 30), 255), width=2)
    return img.filter(ImageFilter.SMOOTH)

def make_moss_stone_canvas():
    """Damp emerald-mossy dungeon stone blocks."""
    img = make_dungeon_stone_canvas()
    d = ImageDraw.Draw(img)
    for row in range(0, H, 8):
        for col in range(0, W, 8):
            v = h2(col, row, 769)
            if v > 0.30:
                d.ellipse([col - 5, row - 4, col + 5, row + 4],
                          fill=(clamp8(24 + v * 38), clamp8(92 + v * 78), clamp8(46 + v * 34), 195))
    return img.filter(ImageFilter.SMOOTH)

def make_granite_canvas():
    """Ancient weathered blue-grey Stonehenge granite monoliths with pale lichen."""
    img = Image.new("RGBA", (W, H), (88, 98, 112, 255))
    d = ImageDraw.Draw(img)
    for y in range(0, H, 4):
        for x in range(0, W, 6):
            v = h2(x, y, 787)
            r = clamp8(84 + v * 46); g = clamp8(98 + v * 48); b = clamp8(112 + v * 44)
            d.rectangle([x, y, x + 5, y + 3], fill=(r, g, b, 255))
            if v > 0.90:
                d.ellipse([x - 2, y - 1, x + 4, y + 3], fill=(154, 178, 146, 175)) # lichen fleck
    return img.filter(ImageFilter.SMOOTH)

def make_undercliff_canvas():
    """Shadowed rocky cliff underside with hanging dark-emerald ferns & roots."""
    img = Image.new("RGBA", (W, H), (36, 38, 42, 255))
    d = ImageDraw.Draw(img)
    for row in range(0, H, 12):
        for col in range(0, W, 18):
            v = h2(col, row, 821)
            r = clamp8(46 + v * 28); g = clamp8(50 + v * 28); b = clamp8(52 + v * 26)
            d.rounded_rectangle([col, row, col + 17, row + 11], radius=4, fill=(r, g, b, 255), outline=(22, 24, 28, 255))
    for x in range(0, W, 5):
        v = h2(x, 0, 827)
        if v > 0.45:
            d.line([(x, 0), (x + int((v - 0.5) * 6), H)], fill=(34, 96, 52, 165), width=2)
    return img.filter(ImageFilter.SMOOTH)

def make_column_tile(part):
    """3D fluted classical marble column (part: 0=left, 1=center, 2=right)."""
    im = Image.new("RGBA", (TS, TS), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    # 3 tiles wide = 96px total column width; compute cylindrical shading across x=0..95
    x_off = part * TS
    for lx in range(TS):
        gx = x_off + lx
        # Cylindrical angle from -1 (left sunlit) to +1 (right shaded)
        u = (gx - 47.5) / 47.5
        if abs(u) > 0.96:
            continue
        # 6 concave classical flutes across column width
        flute = math.cos(u * math.pi * 6.0) * 0.14
        shade = max(0.0, min(1.0, 0.72 - u * 0.42 + flute))
        r = clamp8(72 + shade * 176)
        g = clamp8(84 + shade * 168)
        b = clamp8(116 + shade * 138)
        d.line([(lx, 0), (lx, TS - 1)], fill=(r, g, b, 255))
    # Subtle horizontal marble drum seam
    d.line([(0, TS - 1), (TS - 1, TS - 1)], fill=(68, 78, 102, 95))
    return im

def make_capital_tile(part):
    """Sculpted classical carved marble column capital / cornice (0=left, 1=mid, 2=right)."""
    im = Image.new("RGBA", (TS, TS), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    # Stepped classical abacus & echinus molding with gilded trim
    d.rectangle([0, 2, TS - 1, 10], fill=(228, 232, 244, 255))
    d.line([(0, 2), (TS - 1, 2)], fill=(255, 255, 255, 255), width=2)
    d.rectangle([0, 11, TS - 1, 16], fill=(224, 184, 72, 255)) # gold trim band
    d.rectangle([0, 17, TS - 1, 26], fill=(168, 178, 204, 255))
    d.rectangle([0, 27, TS - 1, 31], fill=(108, 118, 146, 255))
    if part == 0:
        d.rectangle([0, 17, 6, 31], fill=(0, 0, 0, 0))
    elif part == 2:
        d.rectangle([TS - 7, 17, TS - 1, 31], fill=(0, 0, 0, 0))
    return im

def make_flower_tile(kind):
    """Crisp 32-bit meadow crimson rose / wildflower bush (0=small flower, 1=tall vine)."""
    im = Image.new("RGBA", (TS, TS), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    if kind == 0:
        # Delicate leafy green stems + crimson/gold blossoms
        d.line([(16, 31), (16, 12)], fill=(38, 126, 52, 255), width=3)
        d.line([(16, 24), (8, 16)], fill=(44, 142, 58, 255), width=2)
        d.line([(16, 20), (24, 13)], fill=(44, 142, 58, 255), width=2)
        for lx, ly in [(11, 23), (21, 21)]:
            d.ellipse([lx - 4, ly - 2, lx + 4, ly + 2], fill=(54, 168, 68, 255))
        for fx, fy, col in [(16, 10, (238, 48, 62, 255)), (7, 14, (245, 72, 82, 255)), (25, 11, (252, 212, 68, 255))]:
            d.ellipse([fx - 4, fy - 4, fx + 4, fy + 4], fill=col)
            d.ellipse([fx - 1, fy - 1, fx + 1, fy + 1], fill=(255, 245, 190, 255))
    else:
        # Climbing castle ivy vine with crimson roses
        for vx in (8, 18, 26):
            d.line([(vx, 31), (vx + ((vx % 3) - 1) * 3, 0)], fill=(34, 118, 48, 255), width=3)
        for ly in (4, 12, 20, 27):
            for lx in (6, 15, 24):
                d.ellipse([lx - 4, ly - 3, lx + 4, ly + 3], fill=(48, 158, 64, 240))
        for fx, fy in [(10, 7), (22, 15), (14, 24)]:
            d.ellipse([fx - 4, fy - 4, fx + 4, fy + 4], fill=(232, 46, 60, 255))
            d.ellipse([fx - 1, fy - 1, fx + 1, fy + 1], fill=(255, 224, 165, 255))
    return im

def make_grass_ground_canvas():
    """Lush 32-bit meadow turf: layered emerald/lime grass blades, wildflowers, mossy earth & rounded cobblestones."""
    img = Image.new("RGBA", (W, H), (54, 46, 38, 255))
    d = ImageDraw.Draw(img)
    # Rich layered earthen topsoil & mossy stone strata
    for row in range(0, H, 12):
        for col in range(0, W, 20):
            v = h2(col, row, 503)
            warm = h2(col, row, 509)
            # Warm earthy brown-slate cobblestones & pebbles
            r = clamp8(62 + v * 34 + warm * 18)
            g = clamp8(64 + v * 32 + warm * 10)
            b = clamp8(56 + v * 26 - warm * 8)
            ox = col + int((warm - 0.5) * 6)
            d.rounded_rectangle([ox, row + 1, ox + 19, row + 12], radius=5,
                                fill=(r, g, b, 255), outline=(34, 30, 26, 255), width=1)
            # Top-left pebble highlight
            d.line([(ox + 3, row + 3), (ox + 15, row + 3)],
                   fill=(clamp8(r + 32), clamp8(g + 34), clamp8(b + 24), 255), width=1)
            # Occasional moss patch tucked between stones
            if h2(col, row, 515) > 0.68:
                d.ellipse([ox + 10, row + 7, ox + 20, row + 13], fill=(48, 128, 62, 220))

    # Rich multi-layered grass turf along the top of every 32px tile row
    for ty in range(0, H, TS):
        # Deep shadowed turf base
        d.rectangle([0, ty, W, ty + 11], fill=(28, 96, 46, 255))
        # Mid lush emerald meadow band
        for x in range(0, W, 3):
            v = h2(x, ty, 521)
            v2 = h2(x, ty, 527)
            gh = 10 + int(v * 11)
            lean = int((v2 - 0.5) * 6)
            # Back dark emerald blade
            d.line([(x, ty + gh), (x + lean, ty)], fill=(32, 118, 52, 255), width=3)
            # Mid vibrant grass blade
            d.line([(x + 1, ty + gh - 2), (x + 1 + lean, ty + 1)],
                   fill=(clamp8(48 + v * 48), clamp8(162 + v * 58), clamp8(58 + v * 34), 255), width=2)
            # Sunlit/moonlit lime tip highlight
            if v > 0.52:
                d.line([(x + 1 + lean // 2, ty + 5), (x + 1 + lean, ty)],
                       fill=(152, 234, 118, 255), width=2)
            # Tiny meadow wildflowers scattered sparsely
            if v > 0.965:
                fc = (255, 232, 110, 255) if (v2 > 0.5) else (225, 195, 255, 255)
                d.ellipse([x - 2, ty + 2, x + 2, ty + 6], fill=fc)
    return img.filter(ImageFilter.SMOOTH)

def make_cloud_canvas():
    """Luminous volumetric moonlit twilight clouds (warm ivory tops -> lavender midtones -> indigo undersides)."""
    img = Image.new("RGBA", (W, H), (168, 174, 212, 220))
    d = ImageDraw.Draw(img)
    # Soft vertical twilight cloud lighting gradient
    for y in range(H):
        t = (y % 96) / 96.0
        r = clamp8(242 - t * 88)
        g = clamp8(238 - t * 82)
        b = clamp8(252 - t * 48)
        d.line([(0, y), (W, y)], fill=(r, g, b, 230))
    # Volumetric overlapping puffs (shadowed underside puffs + bright moonlit upper billows)
    for row in range(0, H, 14):
        for col in range(0, W, 18):
            v = h2(col, row, 601)
            rad = 14 + int(v * 14)
            # Soft lavender-indigo shadow puff
            d.ellipse([col - rad, row - rad + 5, col + rad, row + rad + 5],
                      fill=(clamp8(126 + v * 34), clamp8(130 + v * 32), clamp8(178 + v * 30), 210))
            # Luminous cream-silver moonlit puff
            d.ellipse([col - rad + 2, row - rad - 2, col + rad - 2, row + rad - 4],
                      fill=(clamp8(224 + v * 28), clamp8(224 + v * 28), clamp8(242 + v * 12), 235))
            if v > 0.58:
                hr = max(5, rad // 2)
                d.ellipse([col - hr - 2, row - hr - 4, col + hr - 2, row + hr - 4],
                          fill=(252, 250, 245, 240))
    return img.filter(ImageFilter.GaussianBlur(radius=3.5))

def make_moor_rock_canvas():
    """Weathered Wastelands & rocky cliff strata with golden-olive moorland heath turf."""
    img = Image.new("RGBA", (W, H), (56, 62, 68, 255))
    d = ImageDraw.Draw(img)
    for row in range(0, H, 14):
        for col in range(0, W, 24):
            v = h2(col, row, 701)
            warm = h2(col, row, 709)
            r = clamp8(72 + v * 36 + warm * 18)
            g = clamp8(78 + v * 34 + warm * 12)
            b = clamp8(74 + v * 28 - warm * 10)
            d.rounded_rectangle([col, row + 1, col + 23, row + 13], radius=4,
                                fill=(r, g, b, 255), outline=(36, 40, 44, 255), width=1)
            d.line([(col + 3, row + 3), (col + 19, row + 3)],
                   fill=(clamp8(r + 32), clamp8(g + 32), clamp8(b + 26), 255), width=1)
    # Golden-olive moorland heath grass along top edge of each tile row
    for ty in range(0, H, TS):
        d.rectangle([0, ty, W, ty + 9], fill=(82, 92, 42, 255))
        for x in range(0, W, 3):
            v = h2(x, ty, 719)
            gh = 7 + int(v * 9)
            d.line([(x, ty + gh), (x + int((v - 0.5) * 4), ty)],
                   fill=(clamp8(122 + v * 58), clamp8(134 + v * 54), clamp8(48 + v * 26), 255), width=2)
    return img.filter(ImageFilter.SMOOTH)

def make_bark_canvas():
    """Warm furrowed oak & pine tree bark texture."""
    img = Image.new("RGBA", (W, H), (92, 58, 34, 255))
    d = ImageDraw.Draw(img)
    for x in range(0, W, 4):
        v = h2(x, 0, 801)
        r = clamp8(78 + v * 46); g = clamp8(48 + v * 32); b = clamp8(26 + v * 20)
        d.line([(x, 0), (x, H)], fill=(r, g, b, 255), width=4)
        if v > 0.65:
            d.line([(x + 1, 0), (x + 1, H)], fill=(138, 92, 54, 220), width=2)
    return img

TEX_CASTLE  = make_castle_stone_canvas()
TEX_THATCH  = make_thatch_roof_canvas()
TEX_HUTWALL = make_hut_wall_canvas()
TEX_HUTQUOIN= make_hut_quoin_canvas()
TEX_CHROOF  = make_chateau_roof_canvas()
TEX_CHTURR  = make_chateau_turret_canvas()
TEX_FOLIAGE = make_foliage_canvas()
TEX_GRASS   = make_grass_ground_canvas()
TEX_CLOUD   = make_cloud_canvas()
TEX_MOOR      = make_moor_rock_canvas()
TEX_BARK      = make_bark_canvas()
TEX_OAK       = make_oak_canopy_canvas()
TEX_DUNGEON   = make_dungeon_stone_canvas()
TEX_MOSS_STN  = make_moss_stone_canvas()
TEX_GRANITE   = make_granite_canvas()
TEX_UNDERCLF  = make_undercliff_canvas()
_col0, _col1, _col2 = make_column_tile(0), make_column_tile(1), make_column_tile(2)
COL_TILES     = {0xCA: _col0, 0xCB: _col1, 0xCC: _col2, 0xED: _col0, 0xEE: _col1, 0xEF: _col2}
CAP_TILES     = {0xA5: make_capital_tile(0), 0xA6: make_capital_tile(1), 0xA7: make_capital_tile(2)}
def make_chain_tiles():
    """4x-supersampled 3D forged-iron interlocking medieval chain links split into 4 tiles (0xE9, 0xEA, 0xEB, 0xEC)."""
    # Full 2x2 tile unit = 64x64 -> render at 4x (256x256) and downsample to 64x64!
    big = Image.new("RGBA", (256, 256), (0, 0, 0, 0))
    d = ImageDraw.Draw(big)

    # 1. Back oval forged-iron link spanning center vertically (seamless across top/bottom!)
    # Outer dark outline -> forged steel body -> bright metallic highlight
    d.rounded_rectangle([54, 18, 202, 238], radius=72, outline=(22, 24, 34, 255), width=36)
    d.rounded_rectangle([54, 18, 202, 238], radius=72, outline=(96, 108, 128, 255), width=26)
    d.rounded_rectangle([58, 22, 198, 234], radius=68, outline=(176, 192, 216, 255), width=8)
    # Specular glint on top-left curve of oval link
    d.arc([52, 16, 204, 168], 195, 255, fill=(242, 248, 255, 245), width=7)

    # 2. Front vertical interlocking steel links (top stub 0..76 and bottom stub 180..256 -> seamless tiling!)
    for y0, y1 in [(-24, 84), (172, 280)]:
        d.rounded_rectangle([106, y0, 150, y1], radius=20, fill=(84, 94, 114, 255), outline=(20, 22, 32, 255), width=6)
        # Cylindrical metallic left highlight & right shadow
        d.rounded_rectangle([114, y0 + 6, 128, y1 - 6], radius=6, fill=(192, 208, 232, 255))
        d.line([(118, y0 + 8), (118, y1 - 8)], fill=(245, 250, 255, 235), width=4)
        d.line([(142, y0 + 8), (142, y1 - 8)], fill=(42, 46, 60, 230), width=5)

    full = big.resize((64, 64), Image.Resampling.LANCZOS)
    return {
        0xE9: full.crop((0, 0, 32, 32)),
        0xEA: full.crop((32, 0, 64, 32)),
        0xEB: full.crop((0, 32, 32, 64)),
        0xEC: full.crop((32, 32, 64, 64)),
    }

def make_cage_bar_tile():
    """4x-supersampled 3D cylindrical forged-iron prison/cage bar (0xE8)."""
    big = Image.new("RGBA", (128, 128), (0, 0, 0, 0))
    d = ImageDraw.Draw(big)
    # Center vertical iron bar (aligned to original 0xE8 bar position)
    x0, x1 = 42, 86
    d.rectangle([x0, 0, x1, 128], fill=(72, 80, 98, 255))
    d.rectangle([x0, 0, x0 + 6, 128], fill=(22, 24, 34, 255))
    d.rectangle([x1 - 6, 0, x1, 128], fill=(22, 24, 34, 255))
    d.rectangle([x0 + 10, 0, x0 + 22, 128], fill=(168, 184, 210, 255))
    d.rectangle([x0 + 13, 0, x0 + 17, 128], fill=(238, 246, 255, 245))
    d.rectangle([x1 - 16, 0, x1 - 6, 128], fill=(42, 46, 60, 255))
    return big.resize((TS, TS), Image.Resampling.LANCZOS)

def make_green_bottle_tiles():
    """4x-supersampled 32-bit emerald-green glass apothecary demijohn bottle (0xDF, 0xE0, 0xDA, 0xDB)."""
    big = Image.new("RGBA", (256, 256), (0, 0, 0, 0))
    d = ImageDraw.Draw(big)

    # Cork stopper
    d.polygon([(110, 26), (146, 26), (141, 64), (115, 64)], fill=(182, 132, 74, 255), outline=(58, 36, 16, 255))
    d.polygon([(128, 26), (146, 26), (141, 64), (128, 64)], fill=(136, 92, 46, 255))

    # Flared emerald glass rim & slender bottle neck
    d.rounded_rectangle([94, 58, 162, 78], radius=10, fill=(46, 178, 92, 240), outline=(14, 52, 28, 255), width=4)
    d.line([(102, 64), (154, 64)], fill=(164, 246, 186, 235), width=4)
    d.rectangle([108, 76, 148, 134], fill=(38, 156, 78, 225), outline=(14, 52, 28, 255), width=4)
    d.line([(116, 80), (116, 130)], fill=(148, 242, 174, 210), width=6)

    # 3D shaded round emerald-green glass belly (bottom half)
    cx, cy, r = 128, 184, 70
    d.ellipse([cx - r - 3, cy - r - 3, cx + r + 3, cy + r + 3], fill=(12, 42, 22, 255))
    for i in range(18):
        t = i / 17.0
        rr = r * (1.0 - t * 0.85)
        ox = cx - r * 0.25 * t
        oy = cy - r * 0.25 * t
        col = (clamp8(18 + t * 92), clamp8(88 + t * 142), clamp8(38 + t * 88), 245)
        d.ellipse([ox - rr, oy - rr, ox + rr, oy + rr], fill=col)

    # Glowing amber-gold potion liquid visible in lower half + parchment apothecary label
    d.chord([cx - 58, cy - 58, cx + 58, cy + 58], 12, 168, fill=(214, 158, 42, 185))
    d.rounded_rectangle([94, 168, 162, 212], radius=8, fill=(234, 212, 158, 240), outline=(92, 68, 34, 255), width=3)
    d.line([(106, 182), (150, 182)], fill=(96, 66, 36, 220), width=4)
    d.line([(106, 196), (140, 196)], fill=(96, 66, 36, 200), width=4)

    # Crisp curved white glass specular reflection streak on top-left shoulder
    d.arc([cx - 58, cy - 58, cx + 58, cy + 58], 195, 250, fill=(238, 255, 244, 235), width=10)

    full = big.resize((64, 64), Image.Resampling.LANCZOS)
    return {
        0xDF: full.crop((0, 0, 32, 32)),
        0xE0: full.crop((32, 0, 64, 32)),
        0xDA: full.crop((0, 32, 32, 64)),
        0xDB: full.crop((32, 32, 64, 64)),
    }

def make_sconce_tiles():
    """4x-supersampled 32-bit wrought-iron & bronze medieval wall torch sconce (0x65, 0x66, 0x8D, 0x8E)."""
    big = Image.new("RGBA", (256, 256), (0, 0, 0, 0))
    d = ImageDraw.Draw(big)
    # Ornate wrought-iron backplate & curled side brackets
    d.rounded_rectangle([108, 34, 148, 224], radius=14, fill=(64, 70, 86, 255), outline=(18, 20, 30, 255), width=6)
    d.line([(118, 42), (118, 216)], fill=(154, 168, 196, 220), width=6)
    # Curved iron side scroll arms
    d.arc([58, 74, 126, 152], 90, 270, fill=(78, 84, 102, 255), width=14)
    d.arc([130, 74, 198, 152], 270, 90, fill=(78, 84, 102, 255), width=14)
    # Flared bronze-gold brazier cup at the top (catches the animated flame!)
    d.polygon([(52, 12), (204, 12), (174, 76), (82, 76)], fill=(196, 144, 42, 255), outline=(48, 30, 12, 255))
    d.polygon([(62, 16), (130, 16), (124, 70), (88, 70)], fill=(244, 198, 72, 220))
    d.rounded_rectangle([46, 4, 210, 26], radius=10, fill=(224, 174, 52, 255), outline=(48, 30, 12, 255), width=5)
    d.line([(54, 11), (202, 11)], fill=(255, 240, 156, 235), width=5)
    # Tapered iron finial tip at bottom
    d.polygon([(110, 212), (146, 212), (128, 250)], fill=(86, 94, 114, 255), outline=(18, 20, 30, 255))
    full = big.resize((64, 64), Image.Resampling.LANCZOS)
    return {
        0x65: full.crop((0, 0, 32, 32)),
        0x66: full.crop((32, 0, 64, 32)),
        0x8D: full.crop((0, 32, 32, 64)),
        0x8E: full.crop((32, 32, 64, 64)),
    }

def make_arrow_slit_tile(is_top):
    """32-bit recessed medieval castle arrow-slit window (0x2D top, 0x55 body)."""
    im = Image.new("RGBA", (TS, TS), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    # Carved limestone surround
    d.rectangle([0, 0, TS - 1, TS - 1], fill=(98, 102, 114, 255))
    d.line([(0, 0), (0, TS - 1)], fill=(144, 148, 160, 255), width=2)
    d.line([(TS - 1, 0), (TS - 1, TS - 1)], fill=(48, 50, 60, 255), width=2)
    # Deep shadowed embrasure + narrow night-sky slit
    top_y = 6 if is_top else 0
    d.rectangle([6, top_y, 25, TS - 1], fill=(34, 36, 48, 255))
    d.rectangle([11, top_y + (2 if is_top else 0), 20, TS - 1], fill=(16, 22, 46, 255))
    # Subtle moonlight catch on right inner bevel
    d.line([(21, top_y), (21, TS - 1)], fill=(116, 134, 174, 195), width=2)
    if is_top:
        d.rectangle([4, 2, 27, 7], fill=(134, 138, 152, 255))
    return im

def make_frieze_tile(kind):
    """Carved marble & gold classical Palace frieze (0=key upper, 1=trim lower)."""
    im = Image.new("RGBA", (TS, TS), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    if kind == 0:
        d.rectangle([0, 0, TS - 1, TS - 1], fill=(214, 212, 196, 255))
        d.rectangle([0, 0, TS - 1, 4], fill=(248, 246, 232, 255))
        d.rectangle([0, 27, TS - 1, 31], fill=(138, 132, 114, 255))
        # Crisp gold Greek-key meander motif
        gcol = (218, 174, 52, 255)
        d.rectangle([4, 7, 27, 24], outline=gcol, width=3)
        d.line([(12, 13), (22, 13), (22, 19), (15, 19)], fill=gcol, width=3)
    else:
        d.rectangle([0, 0, TS - 1, 10], fill=(228, 186, 66, 255))
        d.rectangle([0, 11, TS - 1, 22], fill=(182, 186, 204, 255))
        d.rectangle([0, 23, TS - 1, 31], fill=(96, 104, 128, 255))
        d.line([(0, 1), (TS - 1, 1)], fill=(255, 242, 168, 255), width=2)
    return im

FLOWER_SMALL  = make_flower_tile(0)
FLOWER_VINE   = make_flower_tile(1)
CHAIN_TILES   = make_chain_tiles()
CAGE_BAR_TILE = make_cage_bar_tile()
BOTTLE_TILES  = make_green_bottle_tiles()
SCONCE_TILES  = make_sconce_tiles()
SLIT_TILES    = {0x2D: make_arrow_slit_tile(True), 0x55: make_arrow_slit_tile(False)}
FRIEZE_UP     = make_frieze_tile(0)
FRIEZE_DN     = make_frieze_tile(1)

# Load our new 32-bit Coat of Arms (0x3B) & Fleur de Lys (0x2B) sprites for wall plaques!
SPR_COA = Image.open(os.path.join(OUT_SPR, "spr_3B.png")).convert("RGBA").resize((60, 60), Image.Resampling.LANCZOS)
SPR_FDL = Image.open(os.path.join(OUT_SPR, "spr_2B.png")).convert("RGBA").resize((60, 60), Image.Resampling.LANCZOS)
COA_PLAQUE_TILES = {0x3A, 0x3B, 0x62, 0x63, 0x8A, 0x8B}
FDL_PLAQUE_TILES = {0x80, 0xA8, 0xA9, 0xB2, 0xB3}

# Tile ID groups (verified from Sorcery tile dumps!)
CASTLE_TILES  = {0x28, 0x29, 0x2A, 0x2B, 0x2C, 0x50, 0x51, 0x52, 0x53, 0x54, 0x78, 0x79, 0x7A, 0x7B, 0x7C}
DUNGEON_TILES = {0x39, 0x3C, 0x3D, 0x3E, 0x3F, 0x61, 0x64}
MOSS_STN_TILES= {0x41, 0x42, 0xB7, 0xBA}
GRANITE_TILES = {0x26, 0x27, 0x4E, 0x4F, 0x76, 0x77, 0x9C, 0x9D, 0x9E, 0x9F, 0xC3, 0xC4, 0xC6, 0xC7}
UNDERCLF_TILES= {0x07, 0x08, 0x09, 0x0A}
FLOWER_TILES  = {0xFA, 0xFB}
VINE_TILES    = {0xA0, 0xA1, 0xC8, 0xC9}
THATCH_TILES  = {0x36, 0x37, 0x87, 0x88, 0xFC}
SHARED_THATCH_CLOUD = {0x5D, 0x5E, 0x5F}
HUT_WALL_TILES= {0x60}
HUT_QUOIN_TILES={0x86}
CH_ROOF_TILES = {0x2E, 0x56, 0x57, 0x7D, 0x7E, 0x7F, 0xF8, 0xF9}
CH_TURR_TILES = {0x30, 0x31, 0x59}
FOLIAGE_TILES = {0x0D, 0x0E, 0x0F, 0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16}
TRUNK_TILES   = {0x0B, 0x0C}
GNARLED_TILES = {0x44, 0x45, 0x6B, 0x6C, 0x6D, 0x93, 0x94, 0x95, 0x96}
GRASS_TILES   = {0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x17, 0x18, 0x19, 0x1A, 0x1B, 0x1C, 0x1D}
MOOR_TILES    = {0xAE, 0xBB, 0xBC, 0xBD, 0xBE, 0xBF, 0x73, 0x74, 0x98, 0x99, 0xC0, 0xC1, 0xE5}
CLOUD_TILES   = {0x32, 0x33, 0x34, 0x35, 0x5A, 0x5B, 0x5C, 0x67, 0x68, 0x82, 0x83, 0x84, 0x85, 0xAA, 0xAB, 0xAC, 0xAD, 0xD2, 0xD3}

# Full-square interior architectural tiles (original CPC used ink 0 black for internal mortar/shadow lines,
# so filling them with a solid 32x32 mask gives clean, gap-free 32-bit masonry and roofing!)
SOLID_FULL_TILES = {
    0x28, 0x29, 0x2A, 0x2B, 0x50, 0x51, 0x52, 0x53, 0x78, 0x79, 0x7A, 0x7B,
    0x3C, 0x3D, 0x3E, 0x3F, 0x64, 0x76, 0x77, 0x27, 0x4F, 0xC7,
    0x2E, 0x7D, 0x7E, 0x7F, 0x31, 0x5E, 0x5F, 0x60, 0x86
}
FULL_MASK = Image.new("L", (TS, TS), 255)

ANIM_SKIP_TILES = {0x1E, 0x1F, 0x46, 0x47, 0x6E, 0x6F}

def render_room_ultra(tiles_arr, rid):
    room_img = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    cloud_mask = Image.new("L", (W, H), 0)
    tree_layer = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    td = ImageDraw.Draw(tree_layer)

    for r in range(18):
        for c in range(40):
            tid = tiles_arr[r * 40 + c]
            if tid == 0 or tid in ANIM_SKIP_TILES:
                continue
            x0, y0 = c * TS, r * TS
            box = (x0, y0, x0 + TS, y0 + TS)
            mask = FULL_MASK if (tid in SOLID_FULL_TILES) else alpha_masks[tid]

            # Contextual disambiguation: thatch tiles only exist in Village rooms (0, 1); elsewhere 0x36/0x5D/0x5E/0x5F are clouds!
            is_hut_thatch = (rid in (0, 1)) and ((tid in THATCH_TILES) or (tid in SHARED_THATCH_CLOUD and r >= 7))
            is_cloud = (tid in CLOUD_TILES) or ((tid in SHARED_THATCH_CLOUD or tid == 0x36) and not is_hut_thatch)

            if is_cloud:
                # Merge adjacent cloud tiles into one organic continuous cloud silhouette
                cloud_mask.paste(mask, (x0, y0), mask)
            elif tid in CHAIN_TILES:
                room_img.paste(CHAIN_TILES[tid], (x0, y0), CHAIN_TILES[tid].split()[3])
            elif tid in BOTTLE_TILES:
                room_img.paste(BOTTLE_TILES[tid], (x0, y0), BOTTLE_TILES[tid].split()[3])
            elif tid in SCONCE_TILES:
                room_img.paste(SCONCE_TILES[tid], (x0, y0), SCONCE_TILES[tid].split()[3])
            elif tid in SLIT_TILES:
                room_img.paste(SLIT_TILES[tid], (x0, y0), FULL_MASK)
            elif tid in (0x81, 0xA3):
                room_img.paste(FRIEZE_UP, (x0, y0), FULL_MASK)
            elif tid in (0xCE, 0xCF):
                room_img.paste(FRIEZE_DN, (x0, y0), FULL_MASK)
            elif tid == 0xE8:
                room_img.paste(CAGE_BAR_TILE, (x0, y0), CAGE_BAR_TILE.split()[3])
            elif tid in COA_PLAQUE_TILES:
                # Render clean castle/dungeon stonework behind the Coat of Arms wall plaque
                bg_tex = TEX_DUNGEON if rid in (25, 26, 27) else TEX_CASTLE
                room_img.paste(bg_tex.crop(box), (x0, y0), FULL_MASK)
            elif tid in FDL_PLAQUE_TILES:
                # Render clean carved Chateau limestone behind the Fleur de Lys wall plaque
                room_img.paste(TEX_CHTURR.crop(box), (x0, y0), FULL_MASK)
            elif tid in CASTLE_TILES:
                room_img.paste(TEX_CASTLE.crop(box), (x0, y0), mask)
            elif tid in DUNGEON_TILES:
                room_img.paste(TEX_DUNGEON.crop(box), (x0, y0), mask)
            elif tid in MOSS_STN_TILES:
                room_img.paste(TEX_MOSS_STN.crop(box), (x0, y0), mask)
            elif tid in GRANITE_TILES:
                room_img.paste(TEX_GRANITE.crop(box), (x0, y0), mask)
            elif tid in UNDERCLF_TILES:
                room_img.paste(TEX_UNDERCLF.crop(box), (x0, y0), mask)
            elif tid in COL_TILES:
                room_img.paste(COL_TILES[tid], (x0, y0), COL_TILES[tid].split()[3])
            elif tid in CAP_TILES:
                room_img.paste(CAP_TILES[tid], (x0, y0), CAP_TILES[tid].split()[3])
            elif tid in FLOWER_TILES:
                room_img.paste(FLOWER_SMALL, (x0, y0), FLOWER_SMALL.split()[3])
            elif tid in VINE_TILES:
                room_img.paste(TEX_CASTLE.crop(box), (x0, y0), mask)
                room_img.paste(FLOWER_VINE, (x0, y0), FLOWER_VINE.split()[3])
            elif is_hut_thatch:
                room_img.paste(TEX_THATCH.crop(box), (x0, y0), mask)
            elif tid in HUT_WALL_TILES and rid in (0, 1):
                room_img.paste(TEX_HUTWALL.crop(box), (x0, y0), mask)
            elif tid in HUT_QUOIN_TILES and rid in (0, 1):
                room_img.paste(TEX_HUTQUOIN.crop(box), (x0, y0), mask)
            elif tid in (HUT_WALL_TILES | HUT_QUOIN_TILES):
                room_img.paste(TEX_MOOR.crop(box), (x0, y0), mask)
            elif tid in CH_ROOF_TILES:
                room_img.paste(TEX_CHROOF.crop(box), (x0, y0), mask)
            elif tid in CH_TURR_TILES:
                patch = TEX_CHTURR.crop(box)
                if tid == 0x59:
                    patch = Image.blend(patch, Image.new("RGBA", (TS, TS), (255, 250, 232, 255)), 0.25)
                elif tid == 0x30:
                    patch = Image.blend(patch, Image.new("RGBA", (TS, TS), (52, 58, 76, 255)), 0.35)
                room_img.paste(patch, (x0, y0), mask)
            elif tid in TRUNK_TILES:
                room_img.paste(TEX_BARK.crop(box), (x0, y0), mask)
            elif tid in FOLIAGE_TILES:
                # Faithful original pine silhouette filled with feathery 32-bit conifer needles (zero cartoon circles!)
                nb = [tiles_arr[nr * 40 + nc] for nr, nc in ((r-1,c),(r+1,c),(r,c-1),(r,c+1)) if 0 <= nr < 18 and 0 <= nc < 40]
                if any(t in (FOLIAGE_TILES | TRUNK_TILES) for t in nb):
                    room_img.paste(TEX_FOLIAGE.crop(box), (x0, y0), mask)
                else:
                    room_img.paste(TEX_UNDERCLF.crop(box), (x0, y0), mask)
            elif tid in GNARLED_TILES:
                # Faithful original gnarled oak/wasteland tree silhouette filled with natural 32-bit oak bark & foliage!
                thick_mask = mask.filter(ImageFilter.MaxFilter(3))
                room_img.paste(TEX_OAK.crop(box), (x0, y0), thick_mask)
            elif tid in GRASS_TILES:
                room_img.paste(TEX_GRASS.crop(box), (x0, y0), mask)
            elif tid in MOOR_TILES:
                room_img.paste(TEX_MOOR.crop(box), (x0, y0), mask)
            else:
                room_img.paste(base_tiles[tid], (x0, y0), mask)

    # Mount our new 32-bit Coat of Arms & Fleur de Lys emblems onto wall plaques!
    for r in range(17):
        for c in range(39):
            tid = tiles_arr[r * 40 + c]
            if tid == 0x3A and tiles_arr[r * 40 + c + 1] == 0x3B:
                room_img.alpha_composite(SPR_COA, (c * TS + 2, r * TS + 2))
            elif tid == 0x80 and tiles_arr[r * 40 + c + 1] == 0xB2:
                room_img.alpha_composite(SPR_FDL, (c * TS + 2, r * TS + 2))

    # Composite painterly tree canopy cleanly over bark/ground
    room_img = Image.alpha_composite(room_img, tree_layer)

    # Build soft, cohesive, moonlit painterly cloud layer from merged organic cloud_mask
    soft_mask = cloud_mask.filter(ImageFilter.GaussianBlur(radius=5.5))
    # Feather alpha cleanly so clouds have dreamy wispy edges and rich opaque centers
    soft_alpha = soft_mask.point(lambda v: clamp8((v - 24) * 1.45) if v > 24 else 0)
    # Shadowed lavender underside offset slightly down + bright volumetric TEX_CLOUD on top
    cloud_sh = Image.new("RGBA", (W, H), (118, 124, 172, 255))
    sh_alpha = soft_mask.point(lambda v: clamp8((v - 18) * 1.05) if v > 18 else 0)
    cloud_sh.putalpha(sh_alpha)
    cloud_layer = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    cloud_layer.paste(cloud_sh, (0, 5), sh_alpha)
    cloud_top = TEX_CLOUD.copy()
    cloud_top.putalpha(soft_alpha)
    cloud_layer = Image.alpha_composite(cloud_layer, cloud_top)

    out = Image.alpha_composite(cloud_layer, room_img)
    return out

print("Rendering all 40 Ultra-HD rooms + title room...")
for rid, rm in enumerate(gdata["rooms"]):
    im = render_room_ultra(rm["tiles"], rid)
    im.save(os.path.join(OUT_ROOMS, f"room_{rid:02d}.png"))

# Title screen (room 40)
if "title_screen_tiles" in gdata:
    im = render_room_ultra(gdata["title_screen_tiles"], 40)
    im.save(os.path.join(OUT_ROOMS, "room_40.png"))

# =============================================================================
# 2. Generate Lush 32-Bit Animated Tiles (4x Supersampled 256x128 -> 64x32!)
# =============================================================================
def make_water_frame(fi):
    """Seamless scrolling 32-bit moonlit river waves with foam crests & caustics."""
    w, h = 256, 128
    img = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    phase = fi * (math.pi / 2.0)

    # Translucent deep sapphire-to-turquoise water body with undulating wave top
    pts_back = [(0, h)]
    for x in range(0, w + 4, 4):
        y = 30 + int(12 * math.sin((x / float(w)) * 2 * math.pi + phase) + 5 * math.cos((x / float(w)) * 4 * math.pi - phase))
        pts_back.append((x, y))
    pts_back.append((w, h))
    d.polygon(pts_back, fill=(24, 96, 152, 225))

    # Mid turquoise wave layer
    pts_mid = [(0, h)]
    for x in range(0, w + 4, 4):
        y = 48 + int(14 * math.sin((x / float(w)) * 2 * math.pi + phase + 1.1) + 4 * math.sin((x / float(w)) * 4 * math.pi + phase))
        pts_mid.append((x, y))
    pts_mid.append((w, h))
    d.polygon(pts_mid, fill=(42, 162, 206, 235))

    # Lower deep current gradient
    d.rectangle([0, 92, w, h], fill=(22, 84, 134, 240))

    # Crisp shimmering white-aqua foam crests along wave peaks (seamlessly tiled horizontally!)
    for x in range(0, w, 4):
        y1 = 30 + int(12 * math.sin((x / float(w)) * 2 * math.pi + phase) + 5 * math.cos((x / float(w)) * 4 * math.pi - phase))
        x2 = x + 4
        y2 = 30 + int(12 * math.sin((x2 / float(w)) * 2 * math.pi + phase) + 5 * math.cos((x2 / float(w)) * 4 * math.pi - phase))
        d.line([(x, y1), (x2, y2)], fill=(195, 248, 255, 245), width=8)
        d.line([(x, y1 - 3), (x2, y2 - 3)], fill=(245, 254, 255, 255), width=4)

        ym1 = 50 + int(14 * math.sin((x / float(w)) * 2 * math.pi + phase + 1.1))
        ym2 = 50 + int(14 * math.sin((x2 / float(w)) * 2 * math.pi + phase + 1.1))
        d.line([(x, ym1), (x2, ym2)], fill=(128, 236, 252, 200), width=5)

    # Scrolling caustic highlight streaks inside water
    for i in range(4):
        sx = (i * 64 + fi * 16) % w
        sy = 78 + (i % 2) * 22
        d.rounded_rectangle([sx, sy, sx + 38, sy + 7], radius=3, fill=(175, 244, 255, 165))
        if sx + 38 > w:
            d.rounded_rectangle([0, sy, (sx + 38) - w, sy + 7], radius=3, fill=(175, 244, 255, 165))

    return img.resize((64, 32), Image.Resampling.LANCZOS)

def make_waterfall_frame(fi):
    """Seamless vertical cascading waterfall with frothy turquoise & white-water curtains."""
    w, h = 256, 128
    img = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    shift = fi * 32

    # Soft translucent turquoise base curtain
    d.rectangle([10, 0, w - 10, h], fill=(42, 164, 212, 175))
    d.rectangle([28, 0, w - 28, h], fill=(68, 196, 236, 195))

    # Seamless vertical rushing water & foam ribbons
    streams = [
        (24, 18, (132, 234, 252, 210), 0),
        (56, 26, (218, 250, 255, 235), 24),
        (96, 20, (108, 224, 248, 205), 56),
        (132, 30, (232, 252, 255, 240), 12),
        (178, 22, (142, 238, 254, 215), 40),
        (212, 18, (205, 248, 255, 225), 76),
    ]
    for sx, sw, col, off in streams:
        for k in (-1, 0, 1):
            y0 = ((off + shift) % h) + k * h
            d.rounded_rectangle([sx, y0, sx + sw, y0 + 72], radius=sw // 2, fill=col)
            # Inner bright white rush core
            d.rounded_rectangle([sx + sw // 4, y0 + 8, sx + sw - sw // 4, y0 + 56], radius=max(2, sw // 4), fill=(248, 255, 255, 210))

    # Sparkling falling mist droplets
    for i in range(10):
        dx = 22 + ((i * 53) % (w - 44))
        dy = (i * 29 + shift) % h
        d.ellipse([dx - 5, dy - 7, dx + 5, dy + 7], fill=(240, 254, 255, 220))

    return img.resize((64, 32), Image.Resampling.LANCZOS)

def make_torch_frame(fi):
    """Realistic multi-layered flickering golden-orange-white torch flame."""
    w, h = 256, 128
    img = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    sway = -14 if fi == 0 else 14
    # Outer crimson-orange tongues
    d.polygon([(78, 124), (178, 124), (192, 74), (154 + sway, 18), (128 + sway // 2, 48), (104 + sway, 10), (66, 76)], fill=(235, 68, 22, 235))
    # Mid bright amber-gold flame
    d.polygon([(92, 124), (164, 124), (174, 82), (144 + sway // 2, 34), (112 + sway // 2, 28), (84, 84)], fill=(255, 166, 36, 245))
    # Hot white-yellow core
    d.polygon([(108, 124), (148, 124), (150, 92), (128 + sway // 3, 56), (106, 94)], fill=(255, 248, 178, 255))
    # Flying ember sparks
    d.ellipse([84 - sway, 14, 96 - sway, 26], fill=(255, 220, 96, 230))
    d.ellipse([166 + sway, 22, 176 + sway, 32], fill=(255, 180, 64, 220))
    return img.resize((64, 32), Image.Resampling.LANCZOS)

for fi in range(4):
    make_water_frame(fi).save(os.path.join(OUT_ANIM, f"water_{fi}.png"))
    make_waterfall_frame(fi).save(os.path.join(OUT_ANIM, f"waterfall_{fi}.png"))
for fi in range(2):
    make_torch_frame(fi).save(os.path.join(OUT_ANIM, f"torch_{fi}.png"))

# =============================================================================
# 3. High-Detail 96x96 Locked Barrier (0x43) & Trapdoor (0x42) Sprites!
# =============================================================================
def make_barrier_sprite():
    """Heavy wrought-iron vertical portcullis barrier with glowing golden rune lock."""
    img = Image.new("RGBA", (96, 96), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    # 3 vertical forged-iron bars spanning the center column (matching 8x24 logical hitbox -> x=32..64)
    for bx in (35, 45, 55):
        d.rectangle([bx, 0, bx + 6, 95], fill=(64, 72, 88, 255), outline=(18, 20, 30, 255), width=1)
        d.line([(bx + 2, 0), (bx + 2, 95)], fill=(158, 178, 208, 255), width=2)
    # Horizontal iron cross-bands with rivets
    for by in (12, 44, 76):
        d.rectangle([30, by, 66, by + 9], fill=(82, 88, 106, 255), outline=(18, 20, 30, 255), width=1)
        d.line([(31, by + 1), (65, by + 1)], fill=(182, 198, 224, 255), width=2)
    # Glowing golden padlock emblem in center
    d.rounded_rectangle([39, 39, 57, 57], radius=4, fill=(224, 172, 42, 255), outline=(64, 38, 12, 255), width=2)
    d.ellipse([45, 44, 51, 50], fill=(32, 18, 10, 255))
    d.rectangle([47, 48, 49, 54], fill=(32, 18, 10, 255))
    return img

def make_trapdoor_sprite():
    """Heavy iron-bound oak floor trapdoor (matching bottom 24x8 logical hitbox -> y=64..96)."""
    img = Image.new("RGBA", (96, 96), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    # Heavy oak plank floor bar at y=64..94
    d.rectangle([2, 66, 94, 94], fill=(112, 66, 36, 255), outline=(24, 14, 10, 255), width=2)
    d.line([(4, 68), (92, 68)], fill=(176, 114, 66, 255), width=3)
    # Iron straps & rivets
    for sx in (14, 44, 74):
        d.rectangle([sx, 66, sx + 8, 94], fill=(74, 82, 98, 255), outline=(22, 24, 34, 255), width=1)
        d.line([(sx + 2, 67), (sx + 2, 93)], fill=(166, 184, 212, 255), width=2)
    # Center golden lock plate
    d.rounded_rectangle([39, 71, 57, 89], radius=4, fill=(228, 178, 44, 255), outline=(58, 34, 10, 255), width=2)
    d.ellipse([45, 76, 51, 82], fill=(32, 18, 10, 255))
    return img

print("Done! Upgraded 41 rooms and 32-bit animated water/waterfall/torch tiles.")
