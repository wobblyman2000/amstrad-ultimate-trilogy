#!/usr/bin/env python3
"""
Quack-A-Jack Ultimate — 4x-Supersampled 32-Bit 64x64 Sprite & Tile Generator!
Natively paints every single game asset at 256x256 -> 64x64 Lanczos:
  - Jack the Duck (8 frames: Right 0/2, Left 1/3, Up 4/6, Down 5/7)
  - All 16 iconic Paul Shirley level chasers (4 frames each = 64 sprites!)
  - All 16 sculpted 3D floor tile themes + cracked variants (32 tiles!)
  - Glowing Gold Coins, Mystic Terraductile Egg, 2-frame Bubbling Cooking Pot,
    and 4-frame Swooping Terraductile!
"""
import math
import os
from PIL import Image, ImageDraw, ImageFilter

OUT_SPR = "/home/dave/cpp_projects/QuackAJackUltimate/assets/sprites"
OUT_TIL = "/home/dave/cpp_projects/QuackAJackUltimate/assets/tiles"
os.makedirs(OUT_SPR, exist_ok=True)
os.makedirs(OUT_TIL, exist_ok=True)

SZ = 256  # 4x supersampled -> 64x64

def new_c():
    return Image.new("RGBA", (SZ, SZ), (0, 0, 0, 0))

def finish(img, outline=True, glow=None):
    small = img.resize((64, 64), Image.Resampling.LANCZOS)
    if outline:
        a = small.split()[3]
        dil = a.filter(ImageFilter.MaxFilter(3))
        ol = Image.new("RGBA", (64, 64), (16, 12, 24, 0))
        ol.putalpha(dil.point(lambda v: int(v * 0.85)))
        small = Image.alpha_composite(ol, small)
    if glow:
        gx, gy, rad, rgb, ma = glow
        gl = Image.new("RGBA", (64, 64), (0, 0, 0, 0))
        gd = ImageDraw.Draw(gl)
        for r in range(rad, 0, -2):
            t = 1.0 - r / float(rad)
            gd.ellipse([gx - r, gy - r, gx + r, gy + r], fill=rgb + (int(ma * (t ** 2)),))
        small = Image.alpha_composite(gl, small)
    return small

def sphere(d, cx, cy, r, base, hi, sh):
    for i in range(18):
        t = i / 17.0
        rr = r * (1.0 - t * 0.86)
        ox, oy = cx - r * 0.26 * t, cy - r * 0.26 * t
        if t < 0.55:
            u = t / 0.55
            col = tuple(int(sh[k] + (base[k] - sh[k]) * u) for k in range(3))
        else:
            u = (t - 0.55) / 0.45
            col = tuple(int(base[k] + (hi[k] - base[k]) * u) for k in range(3))
        d.ellipse([ox - rr, oy - rr, ox + rr, oy + rr], fill=col + (255,))
    sr = r * 0.16
    d.ellipse([cx - r * 0.4 - sr, cy - r * 0.4 - sr, cx - r * 0.4 + sr, cy - r * 0.4 + sr], fill=(255, 255, 255, 210))

# =============================================================================
# 1. JACK THE DUCK (jack_0..7.png: 0/2=Right, 1/3=Left, 4/6=Up, 5/7=Down)
# =============================================================================
def draw_duck(idx, dark=False):
    img = new_c(); d = ImageDraw.Draw(img)
    step = 1 if (idx in (2, 3, 6, 7)) else -1
    bob = step * 6
    # Color palette (Golden Jack vs Evil Obsidian Black Jack for Level 15!)
    body_b = (42, 40, 56) if dark else (246, 204, 48)
    body_h = (98, 92, 128) if dark else (255, 246, 156)
    body_s = (18, 16, 28) if dark else (196, 134, 18)
    bill_c = (210, 48, 42, 255) if dark else (245, 134, 28, 255)
    bill_h = (255, 118, 96, 255) if dark else (255, 198, 86, 255)
    eye_c  = (255, 42, 48, 255) if dark else (20, 22, 34, 255)

    # Waddling webbed feet
    d.ellipse([86 + step * 10, 206, 126 + step * 10, 236], fill=bill_c)
    d.ellipse([130 - step * 10, 206, 170 - step * 10, 236], fill=bill_c)

    if idx in (0, 2, 1, 3):  # Side view (Right / Left)
        fx = 1 if idx in (0, 2) else -1
        # Plump duck body + tail feather
        d.polygon([(128 - fx * 66, 152 + bob), (128 - fx * 102, 124 + bob), (128 - fx * 72, 184 + bob)], fill=body_b + (255,))
        sphere(d, 128 - fx * 12, 166 + bob, 64, body_b, body_h, body_s)
        # Flapping wing
        wy = 158 + bob + step * 10
        d.ellipse([128 - fx * 54 - 28, wy - 20, 128 - fx * 10 + 28, wy + 28], fill=body_s + (255,))
        d.ellipse([128 - fx * 50 - 24, wy - 18, 128 - fx * 12 + 24, wy + 22], fill=body_h + (255,))
        # Head
        hx = 128 + fx * 26
        sphere(d, hx, 88 + bob, 48, body_b, body_h, body_s)
        # Orange duck bill
        bx0 = hx + fx * 32
        bx1 = hx + fx * 86
        d.ellipse([min(bx0, bx1), 82 + bob, max(bx0, bx1), 114 + bob], fill=bill_c)
        d.line([(bx0, 92 + bob), (bx1 - fx * 8, 92 + bob)], fill=bill_h, width=6)
        # Expressive eye
        ex = hx + fx * 18
        d.ellipse([ex - 12, 68 + bob, ex + 12, 92 + bob], fill=(255, 255, 255, 255))
        d.ellipse([ex - 6 + fx * 3, 73 + bob, ex + 6 + fx * 3, 86 + bob], fill=eye_c)
        d.ellipse([ex - 3 + fx * 3, 74 + bob, ex + 1 + fx * 3, 78 + bob], fill=(255, 255, 255, 255))
    elif idx in (4, 6):  # Up (back view)
        sphere(d, 128, 164 + bob, 66, body_b, body_h, body_s)
        # Side wings
        d.ellipse([44, 138 + bob + step * 8, 86, 196 + bob + step * 8], fill=body_s + (255,))
        d.ellipse([170, 138 + bob - step * 8, 212, 196 + bob - step * 8], fill=body_s + (255,))
        sphere(d, 128, 88 + bob, 50, body_b, body_h, body_s)
        # Cute tail tuft
        d.polygon([(112, 192 + bob), (144, 192 + bob), (128, 224 + bob)], fill=body_h + (255,))
    else:  # Down (front view!)
        sphere(d, 128, 166 + bob, 64, body_b, body_h, body_s)
        d.ellipse([44, 140 + bob + step * 8, 88, 194 + bob + step * 8], fill=body_s + (255,))
        d.ellipse([168, 140 + bob - step * 8, 212, 194 + bob - step * 8], fill=body_s + (255,))
        sphere(d, 128, 90 + bob, 50, body_b, body_h, body_s)
        # Eyes
        for ex in (108, 148):
            d.ellipse([ex - 12, 66 + bob, ex + 12, 90 + bob], fill=(255, 255, 255, 255))
            d.ellipse([ex - 6, 72 + bob, ex + 6, 84 + bob], fill=eye_c)
            d.ellipse([ex - 3, 73 + bob, ex + 1, 77 + bob], fill=(255, 255, 255, 255))
        # Front duck bill
        d.ellipse([96, 94 + bob, 160, 126 + bob], fill=bill_c)
        d.arc([100, 96 + bob, 156, 122 + bob], 180, 360, fill=bill_h, width=6)

    return finish(img)

for i in range(8):
    draw_duck(i, dark=False).save(os.path.join(OUT_SPR, f"jack_{i}.png"))

# =============================================================================
# 2. PROPS: COINS, EGG, BUBBLING COOKING POT (2f), SWOOPING TERRADUCTILE (4f)
# =============================================================================
def draw_coins():
    img = new_c(); d = ImageDraw.Draw(img)
    for cx, cy in [(94, 178), (156, 184), (126, 144), (104, 114), (150, 122)]:
        d.ellipse([cx - 38, cy - 26, cx + 38, cy + 32], fill=(168, 112, 16, 255))
        d.ellipse([cx - 38, cy - 32, cx + 38, cy + 24], fill=(248, 204, 48, 255), outline=(146, 92, 14, 255), width=4)
        d.ellipse([cx - 26, cy - 22, cx + 26, cy + 14], outline=(255, 244, 158, 255), width=4)
    return finish(img, glow=(32, 32, 24, (255, 224, 80), 85))

def draw_egg():
    img = new_c(); d = ImageDraw.Draw(img)
    # Pearlescent mystic teal-gold speckled Terraductile Egg!
    d.ellipse([54, 26, 202, 232], fill=(42, 124, 152, 255))
    sphere(d, 128, 134, 78, (118, 224, 242), (242, 255, 255), (36, 108, 142))
    # Mystical golden-violet spots on shell
    for sx, sy, sr, col in [(98, 108, 14, (245, 202, 62, 220)), (152, 148, 18, (186, 118, 242, 215)),
                            (108, 174, 13, (186, 118, 242, 215)), (144, 88, 10, (245, 202, 62, 220))]:
        d.ellipse([sx - sr, sy - sr, sx + sr, sy + sr], fill=col)
    return finish(img, glow=(32, 32, 28, (110, 238, 255), 115))

def draw_pot(f):
    img = new_c(); d = ImageDraw.Draw(img)
    # Glowing fire flames underneath cooking pot!
    sw = -10 if f == 0 else 10
    d.polygon([(64, 240), (192, 240), (168 + sw, 190), (128, 214), (88 + sw, 188)], fill=(242, 74, 22, 255))
    d.polygon([(84, 240), (172, 240), (146 + sw // 2, 204), (108 + sw // 2, 202)], fill=(255, 198, 48, 255))
    # Cast-iron cooking cauldron
    d.ellipse([28, 120, 68, 162], outline=(78, 86, 104, 255), width=10)
    d.ellipse([188, 120, 228, 162], outline=(78, 86, 104, 255), width=10)
    sphere(d, 128, 156, 82, (56, 62, 76), (144, 158, 182), (20, 22, 32))
    d.ellipse([48, 78, 208, 118], fill=(82, 90, 108, 255), outline=(24, 26, 36, 255), width=5)
    # Bubbling hot broth & steam
    d.ellipse([60, 86, 196, 112], fill=(238, 134, 42, 255))
    d.ellipse([78, 90, 178, 108], fill=(255, 212, 86, 255))
    for bx, by, br in ([(96, 68, 14), (154, 48, 12), (128, 82, 11)] if f == 0 else [(104, 46, 12), (150, 72, 15), (122, 62, 10)]):
        sphere(d, bx, by, br, (255, 198, 96), (255, 252, 232), (186, 102, 32))
    return finish(img, glow=(32, 48, 24, (255, 120, 40), 90))

def draw_terra(f):
    """Fierce winged prehistoric Terraductile swooping down when timer hits 0!"""
    img = new_c(); d = ImageDraw.Draw(img)
    flap = int(round(math.sin(f * math.pi / 2.0) * 52.0))
    # Huge leathery violet-crimson bat/pterodactyl wings
    d.polygon([(128, 122), (12, 68 + flap), (44, 158 + flap // 2), (108, 156)], fill=(156, 36, 78, 255))
    d.polygon([(128, 122), (244, 68 + flap), (212, 158 + flap // 2), (148, 156)], fill=(156, 36, 78, 255))
    # Armored body & head crest
    sphere(d, 128, 134, 46, (192, 52, 92), (248, 126, 148), (92, 18, 42))
    d.polygon([(128, 34), (152, 96), (104, 96)], fill=(238, 188, 52, 255))
    # Fierce golden beak & glowing red eyes
    d.polygon([(104, 126), (152, 126), (128, 196)], fill=(246, 178, 38, 255))
    sphere(d, 108, 112, 11, (255, 242, 72), (255, 255, 240), (186, 98, 14))
    sphere(d, 148, 112, 11, (255, 242, 72), (255, 255, 240), (186, 98, 14))
    return finish(img, glow=(32, 32, 26, (255, 80, 110), 95))

draw_coins().save(os.path.join(OUT_SPR, "coins.png"))
draw_egg().save(os.path.join(OUT_SPR, "egg.png"))
for i in range(2): draw_pot(i).save(os.path.join(OUT_SPR, f"pot_{i}.png"))
for i in range(4): draw_terra(i).save(os.path.join(OUT_SPR, f"terra_{i}.png"))

# =============================================================================
# 3. ALL 16 ICONIC LEVEL CHASERS (enemy_00_0..3.png .. enemy_15_0..3.png)
# =============================================================================
def draw_enemy(lv, f):
    img = new_c(); d = ImageDraw.Draw(img)
    facing = -1 if (f in (1, 3)) else 1
    bob = (1 if (f >= 2) else -1) * 8

    if lv == 0:  # Lv1: Vampire Rabbits
        d.ellipse([76, 18 + bob, 114, 120 + bob], fill=(232, 224, 244, 255))
        d.ellipse([142, 18 + bob, 180, 120 + bob], fill=(232, 224, 244, 255))
        d.ellipse([86, 36 + bob, 104, 106 + bob], fill=(236, 148, 178, 255))
        d.ellipse([152, 36 + bob, 170, 106 + bob], fill=(236, 148, 178, 255))
        sphere(d, 128, 152 + bob, 68, (226, 218, 242), (255, 255, 255), (138, 122, 176))
        sphere(d, 102 + facing * 8, 134 + bob, 14, (245, 34, 48), (255, 200, 200), (124, 12, 22))
        sphere(d, 154 + facing * 8, 134 + bob, 14, (245, 34, 48), (255, 200, 200), (124, 12, 22))
        # Sharp white vampire fangs
        d.polygon([(104, 174 + bob), (118, 174 + bob), (111, 208 + bob)], fill=(255, 255, 255, 255))
        d.polygon([(138, 174 + bob), (152, 174 + bob), (145, 208 + bob)], fill=(255, 255, 255, 255))
    elif lv == 1:  # Lv2: Filthy Ghosts
        d.pieslice([52, 34 + bob, 204, 198 + bob], 180, 360, fill=(142, 232, 168, 225))
        d.polygon([(52, 116 + bob), (204, 116 + bob), (212, 224 + bob), (172, 198 + bob), (128, 232 + bob), (84, 198 + bob), (44, 224 + bob)], fill=(116, 212, 148, 225))
        sphere(d, 102 + facing * 10, 112 + bob, 15, (255, 52, 62), (255, 220, 210), (132, 12, 22))
        sphere(d, 154 + facing * 10, 112 + bob, 15, (255, 52, 62), (255, 220, 210), (132, 12, 22))
        d.ellipse([108 + facing * 10, 144 + bob, 148 + facing * 10, 184 + bob], fill=(22, 38, 28, 240))
    elif lv == 2:  # Lv3: Kevin the Prawn
        d.arc([48, 42 + bob, 208, 214 + bob], 35, 310, fill=(242, 86, 54, 255), width=42)
        d.arc([54, 48 + bob, 202, 208 + bob], 45, 290, fill=(255, 162, 118, 255), width=14)
        sphere(d, 168 if facing > 0 else 88, 96 + bob, 14, (20, 18, 28), (255, 255, 255), (10, 10, 16))
        # Whiskers
        ax = 188 if facing > 0 else 68
        d.line([(ax, 84 + bob), (ax + facing * 52, 52 + bob)], fill=(255, 178, 128, 255), width=6)
        d.line([(ax, 98 + bob), (ax + facing * 54, 118 + bob)], fill=(255, 178, 128, 255), width=6)
    elif lv == 3:  # Lv4: Space-Hoppers
        # Retro orange hopper ball + twin handles!
        d.line([(92, 48 + bob), (112, 92 + bob)], fill=(238, 122, 28, 255), width=18)
        d.line([(164, 48 + bob), (144, 92 + bob)], fill=(238, 122, 28, 255), width=18)
        sphere(d, 128, 152 + bob, 78, (245, 118, 26), (255, 212, 102), (168, 52, 12))
        d.ellipse([96, 126 + bob, 118, 152 + bob], fill=(255, 255, 255, 255))
        d.ellipse([138, 126 + bob, 160, 152 + bob], fill=(255, 255, 255, 255))
        d.ellipse([104 + facing * 4, 134 + bob, 114 + facing * 4, 146 + bob], fill=(18, 16, 26, 255))
        d.ellipse([146 + facing * 4, 134 + bob, 156 + facing * 4, 146 + bob], fill=(18, 16, 26, 255))
        d.arc([94, 158 + bob, 162, 198 + bob], 0, 180, fill=(28, 14, 18, 255), width=10)
    elif lv == 4:  # Lv5: Sue's Nose
        d.polygon([(128, 36 + bob), (188, 174 + bob), (68, 174 + bob)], fill=(244, 188, 156, 255))
        sphere(d, 128, 168 + bob, 66, (244, 184, 152), (255, 228, 206), (178, 112, 86))
        d.ellipse([86, 174 + bob, 118, 202 + bob], fill=(78, 36, 32, 255))
        d.ellipse([138, 174 + bob, 170, 202 + bob], fill=(78, 36, 32, 255))
    elif lv == 5:  # Lv6: Raw Burgers
        d.pieslice([42, 46 + bob, 214, 154 + bob], 180, 360, fill=(232, 168, 72, 255)) # sesame bun top
        d.rounded_rectangle([38, 108 + bob, 218, 134 + bob], radius=10, fill=(76, 196, 68, 255)) # lettuce
        d.rounded_rectangle([40, 128 + bob, 216, 166 + bob], radius=14, fill=(198, 42, 52, 255)) # raw patty!
        d.rounded_rectangle([44, 162 + bob, 212, 202 + bob], radius=18, fill=(216, 148, 56, 255)) # bottom bun
        for sx, sy in [(92, 74), (128, 66), (164, 76), (112, 88), (148, 86)]:
            d.ellipse([sx - 5, sy - 3 + bob, sx + 5, sy + 3 + bob], fill=(255, 246, 208, 255))
    elif lv == 6:  # Lv7: Vralos Castle Knights
        sphere(d, 128, 132 + bob, 76, (108, 118, 142), (208, 222, 244), (42, 48, 66))
        d.polygon([(128, 18 + bob), (156, 76 + bob), (100, 76 + bob)], fill=(216, 42, 52, 255)) # crimson plume
        d.rectangle([72, 116 + bob, 184, 142 + bob], fill=(18, 20, 32, 255)) # visor slit
        d.ellipse([96 + facing * 6, 122 + bob, 112 + facing * 6, 136 + bob], fill=(255, 208, 56, 255))
        d.ellipse([144 + facing * 6, 122 + bob, 160 + facing * 6, 136 + bob], fill=(255, 208, 56, 255))
    elif lv == 7:  # Lv8: Orack the Lame Duck (Purple rival duck!)
        sphere(d, 128, 152 + bob, 66, (158, 76, 216), (222, 154, 255), (84, 32, 132))
        sphere(d, 128 + facing * 22, 84 + bob, 46, (158, 76, 216), (222, 154, 255), (84, 32, 132))
        bx = 128 + facing * 66
        d.ellipse([min(128 + facing * 32, bx), 78 + bob, max(128 + facing * 32, bx), 108 + bob], fill=(242, 198, 42, 255))
        d.ellipse([128 + facing * 34 - 10, 64 + bob, 128 + facing * 34 + 10, 84 + bob], fill=(255, 42, 52, 255))
    elif lv == 8:  # Lv9: Stomp Feet
        d.rounded_rectangle([88, 32 + bob, 168, 168 + bob], radius=24, fill=(238, 182, 148, 255))
        d.ellipse([52, 138 + bob, 204, 224 + bob], fill=(238, 182, 148, 255))
        for tx in (68, 96, 124, 152, 180):
            d.ellipse([tx - 14, 192 + bob, tx + 14, 226 + bob], fill=(248, 198, 166, 255), outline=(148, 92, 68, 255), width=3)
    elif lv == 9:  # Lv10: Speed Demons (Fast Red Imps!)
        d.polygon([(78, 36 + bob), (112, 88 + bob), (66, 102 + bob)], fill=(232, 42, 48, 255))
        d.polygon([(178, 36 + bob), (144, 88 + bob), (190, 102 + bob)], fill=(232, 42, 48, 255))
        sphere(d, 128, 144 + bob, 68, (226, 44, 52), (255, 138, 112), (118, 14, 22))
        sphere(d, 102, 128 + bob, 15, (255, 232, 64), (255, 255, 230), (186, 112, 12))
        sphere(d, 154, 128 + bob, 15, (255, 232, 64), (255, 255, 230), (186, 112, 12))
    elif lv == 10:  # Lv11: Pansies
        for ang in range(0, 360, 72):
            rx = 128 + math.cos(math.radians(ang)) * 56
            ry = 128 + bob + math.sin(math.radians(ang)) * 56
            sphere(d, rx, ry, 46, (164, 62, 218), (228, 154, 255), (86, 22, 136))
        sphere(d, 128, 128 + bob, 38, (248, 206, 48), (255, 248, 168), (186, 122, 16))
        d.ellipse([112, 116 + bob, 122, 128 + bob], fill=(24, 16, 32, 255))
        d.ellipse([134, 116 + bob, 144, 128 + bob], fill=(24, 16, 32, 255))
    elif lv == 11:  # Lv12: Walls Have Ears
        d.ellipse([54, 34 + bob, 202, 222 + bob], fill=(242, 184, 152, 255), outline=(156, 94, 68, 255), width=8)
        d.arc([78, 58 + bob, 178, 194 + bob], 200, 120, fill=(168, 104, 78, 255), width=14)
        d.ellipse([104, 112 + bob, 152, 168 + bob], fill=(176, 114, 86, 255))
    elif lv == 12:  # Lv13: Walking Eggs
        d.line([(104, 188), (94 + bob, 236)], fill=(238, 148, 36, 255), width=12)
        d.line([(152, 188), (162 - bob, 236)], fill=(238, 148, 36, 255), width=12)
        sphere(d, 128, 122 + bob // 2, 74, (244, 238, 220), (255, 255, 255), (176, 164, 138))
        d.line([(68, 122 + bob // 2), (104, 102 + bob // 2), (132, 128 + bob // 2), (164, 104 + bob // 2), (192, 122 + bob // 2)], fill=(42, 34, 28, 255), width=7)
    elif lv == 13:  # Lv14: Zippy!
        sphere(d, 128, 132 + bob, 76, (242, 144, 38), (255, 212, 102), (168, 72, 14))
        d.ellipse([86, 86 + bob, 122, 122 + bob], fill=(255, 255, 255, 255))
        d.ellipse([134, 86 + bob, 170, 122 + bob], fill=(255, 255, 255, 255))
        d.ellipse([98, 96 + bob, 112, 112 + bob], fill=(28, 86, 218, 255))
        d.ellipse([144, 96 + bob, 158, 112 + bob], fill=(28, 86, 218, 255))
        # Iconic zipper mouth!
        d.rectangle([76, 154 + bob, 180, 174 + bob], fill=(42, 46, 62, 255))
        for zx in range(84, 176, 16):
            d.rectangle([zx, 156 + bob, zx + 8, 172 + bob], fill=(224, 232, 248, 255))
    elif lv == 14:  # Lv15: Black Jack!
        return draw_duck(f % 4, dark=True)
    else:  # Lv16: Invisible Chasers (faint shimmering ghostly silhouette!)
        d.ellipse([58, 52 + bob, 198, 204 + bob], outline=(168, 224, 255, 72), width=8)
        d.ellipse([96, 108 + bob, 114, 126 + bob], fill=(195, 240, 255, 95))
        d.ellipse([142, 108 + bob, 160, 126 + bob], fill=(195, 240, 255, 95))
        return finish(img, outline=False)

    return finish(img)

for lv in range(16):
    for f in range(4):
        draw_enemy(lv, f).save(os.path.join(OUT_SPR, f"enemy_{lv:02d}_{f}.png"))

# =============================================================================
# 4. 16 SCULPTED 3D FLOOR TILES + CRACKED VARIANTS + GAP TILE (64x64)
# =============================================================================
TILE_PALETTES = [
    ((142, 54, 62),  (198, 96, 98),  (78, 24, 32)),   # Lv1 Crimson Vampire Stone
    ((42, 134, 72),  (98, 198, 118), (18, 72, 38)),   # Lv2 Haunted Emerald Moss
    ((118, 126, 146),(182, 192, 212),(58, 64, 82)),   # Lv3 Silver Slate
    ((64, 142, 86),  (124, 208, 132),(30, 82, 44)),   # Lv4 Meadow Turf Stone
    ((148, 118, 56), (212, 178, 96), (84, 62, 24)),   # Lv5 Golden Sandstone
    ((146, 78, 48),  (208, 128, 82), (82, 38, 20)),   # Lv6 Terracotta Brick
    ((78, 86, 124),  (136, 148, 196),(38, 42, 72)),   # Lv7 Vralos Castle Blue Stone
    ((124, 62, 146), (186, 112, 212),(64, 26, 84)),   # Lv8 Amethyst Temple
    ((112, 92, 68),  (172, 146, 112),(58, 46, 32)),   # Lv9 Stomp Cobble
    ((156, 46, 52),  (222, 98, 88),  (86, 20, 26)),   # Lv10 Magma Obsidian
    ((56, 148, 126), (114, 214, 186),(24, 82, 72)),   # Lv11 Jade Garden
    ((128, 108, 74), (192, 168, 122),(68, 54, 34)),   # Lv12 Carved Limestone
    ((76, 128, 166), (138, 194, 232),(34, 68, 98)),   # Lv13 Ice Sapphire
    ((152, 86, 42),  (218, 146, 82), (86, 42, 18)),   # Lv14 Warm Amber Tile
    ((68, 74, 108),  (128, 138, 186),(32, 36, 62)),   # Lv15 Midnight Obsidian
    ((96, 82, 138),  (158, 142, 208),(46, 38, 78)),   # Lv16 Mystic Violet
]

def draw_floor_tile(lv, cracked=False):
    img = new_c(); d = ImageDraw.Draw(img)
    base, hi, sh = TILE_PALETTES[lv]
    # Sculpted 3D beveled stone slab with recessed mortar border
    d.rounded_rectangle([6, 6, 250, 250], radius=16, fill=base + (255,), outline=(22, 20, 32, 255), width=8)
    # Top & left sunlit bevel
    d.line([(18, 14), (238, 14)], fill=hi + (255,), width=12)
    d.line([(14, 18), (14, 238)], fill=hi + (255,), width=12)
    # Bottom & right deep 3D shadow bevel
    d.line([(18, 242), (238, 242)], fill=sh + (255,), width=14)
    d.line([(242, 18), (242, 238)], fill=sh + (255,), width=14)
    # Subtle carved inner architectural trim
    d.rounded_rectangle([34, 34, 222, 222], radius=10, outline=sh + (135,), width=5)
    d.rounded_rectangle([38, 38, 218, 218], radius=8, outline=hi + (115,), width=3)
    if cracked:
        # Dramatic jagged fracture lines across the slab!
        d.line([(42, 54), (112, 118), (146, 98), (212, 198)], fill=(20, 16, 26, 240), width=10)
        d.line([(112, 118), (74, 204)], fill=(20, 16, 26, 230), width=8)
        d.line([(146, 98), (196, 56)], fill=(20, 16, 26, 220), width=6)
    return img.resize((64, 64), Image.Resampling.LANCZOS)

for lv in range(16):
    draw_floor_tile(lv, False).save(os.path.join(OUT_TIL, f"tile_lv{lv:02d}.png"))
    draw_floor_tile(lv, True).save(os.path.join(OUT_TIL, f"tile_cracked_lv{lv:02d}.png"))

# Abyss gap tile (translucent dark shadow rim so the painterly chasm peeks through!)
gap = new_c(); gd = ImageDraw.Draw(gap)
gd.rectangle([0, 0, 256, 256], fill=(6, 4, 14, 165))
gd.rectangle([0, 0, 256, 24], fill=(0, 0, 0, 210))
gd.rectangle([0, 0, 24, 256], fill=(0, 0, 0, 195))
gap.resize((64, 64), Image.Resampling.LANCZOS).save(os.path.join(OUT_TIL, "gap_tile.png"))

print("Generated all 64x64 4x-supersampled Quack-A-Jack Ultimate sprites & tiles!")
