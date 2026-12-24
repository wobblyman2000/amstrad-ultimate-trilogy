#!/usr/bin/env python3
"""Generate 4x-supersampled 32-bit Ultimate Edition tiles, sprites, and top lab header for Frank 'N' Stein Ultimate."""
import math
import os
from PIL import Image, ImageDraw

BASE = "/home/dave/cpp_projects/FrankNSteinUltimate/assets"
TILE_DIR = os.path.join(BASE, "tiles")
SPR_DIR = os.path.join(BASE, "sprites")
BG_DIR = os.path.join(BASE, "backgrounds")
os.makedirs(TILE_DIR, exist_ok=True)
os.makedirs(SPR_DIR, exist_ok=True)
os.makedirs(BG_DIR, exist_ok=True)

TS = 128  # 4x -> 32x32 tiles

def save_tile(tid, img):
    img.resize((32, 32), Image.Resampling.LANCZOS).save(os.path.join(TILE_DIR, f"tile_{tid:02X}.png"))

def save_spr(name, img, tw, th):
    img.resize((tw, th), Image.Resampling.LANCZOS).save(os.path.join(SPR_DIR, f"{name}.png"))

def make_tiles():
    # 7 sculpted 3D dungeon floor styles (0x02 .. 0x08)
    floor_palettes = [
        ((96, 106, 128), (145, 158, 184), (52, 58, 76), "brick"),    # 0x02 Slate castle brick
        ((126, 86, 62),  (176, 128, 92),  (72, 46, 32), "timber"),   # 0x03 Oak & iron beams
        ((76, 118, 102), (122, 174, 150), (40, 68, 58), "moss"),     # 0x04 Mossy lab stone
        ((118, 94, 134), (168, 140, 188), (64, 48, 78), "obsidian"), # 0x05 Amethyst crypt stone
        ((134, 112, 74), (192, 166, 116), (76, 60, 36), "brass"),    # 0x06 Riveted brass deck
        ((82, 102, 136), (130, 158, 202), (44, 56, 82), "steel"),    # 0x07 Riveted steel grate
        ((136, 76, 76),  (188, 118, 112), (76, 38, 40), "crimson"),  # 0x08 Crimson kiln brick
    ]
    for i, (base, hi, sh, kind) in enumerate(floor_palettes):
        tid = 0x02 + i
        im = Image.new("RGBA", (TS, TS), (0, 0, 0, 0))
        d = ImageDraw.Draw(im)
        d.rectangle([0, 4, TS - 1, TS - 1], fill=base + (255,), outline=(18, 16, 24, 255), width=4)
        # Top bevel & bottom shadow
        d.rectangle([4, 4, TS - 5, 18], fill=hi + (255,))
        d.rectangle([4, TS - 18, TS - 5, TS - 5], fill=sh + (255,))
        if kind in ("brick", "moss", "obsidian", "crimson"):
            d.line([0, 64, TS, 64], fill=sh + (255,), width=5)
            d.line([64, 4, 64, 64], fill=sh + (255,), width=5)
            d.line([32, 64, 32, TS], fill=sh + (255,), width=5)
            d.line([96, 64, 96, TS], fill=sh + (255,), width=5)
            if kind == "moss":
                d.ellipse([14, 10, 52, 34], fill=(66, 178, 96, 220))
                d.ellipse([78, 12, 114, 30], fill=(82, 198, 108, 200))
        elif kind == "timber":
            for y in (36, 72, 102):
                d.line([4, y, TS - 5, y], fill=sh + (255,), width=4)
            for rx in (18, 110):
                d.ellipse([rx - 7, 22, rx + 7, 36], fill=(210, 218, 228, 255), outline=(30, 32, 42, 255), width=3)
        else:  # brass / steel
            for rx in (20, 64, 108):
                for ry in (30, 96):
                    d.ellipse([rx - 8, ry - 8, rx + 8, ry + 8], fill=hi + (255,), outline=sh + (255,), width=3)
            d.line([8, 64, TS - 9, 64], fill=sh + (255,), width=5)
        save_tile(tid, im)

    # 0x01: Coiled Brass & Emerald Launch Spring
    im = Image.new("RGBA", (TS, TS), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    d.rounded_rectangle([8, 10, 120, 30], radius=8, fill=(84, 232, 136, 255), outline=(22, 64, 36, 255), width=4)
    d.rectangle([20, 14, 108, 20], fill=(185, 255, 208, 255))
    for y in (36, 56, 76, 96):
        d.line([24, y, 104, y + 12], fill=(238, 196, 74, 255), width=11)
        d.line([24, y - 2, 104, y + 10], fill=(255, 236, 152, 255), width=4)
    d.rounded_rectangle([8, 104, 120, 124], radius=6, fill=(96, 106, 126, 255), outline=(22, 24, 34, 255), width=4)
    save_tile(0x01, im)

    # 0x09..0x0C: Authentic 2-tile-wide Gothic Castle Stone Steps (exact architecture of the original game!)
    # Each pair forms ONE solid wide Gothic stone step with a thick overhanging stone tread,
    # vertical stone riser, and clean diagonal stone underside connecting seamlessly to the next step:
    #   Left-descending (/):  [0x09 = front step & riser][0x0A = back tread & diagonal underside]
    #   Right-descending (\): [0x0B = back tread & diagonal underside][0x0C = front step & riser]
    st_mid = (96, 106, 128, 255)
    st_dk  = (72, 80, 100, 255)
    st_sh  = (46, 52, 68, 255)
    st_out = (18, 16, 24, 255)

    for tid in (0x09, 0x0A, 0x0B, 0x0C):
        im = Image.new("RGBA", (TS, TS), (0, 0, 0, 0))
        d = ImageDraw.Draw(im)
        if tid == 0x09:  # Left-descending: FRONT half (overhanging stone tread + vertical masonry riser)
            # Lower solid masonry riser block (inset 20px from left edge for classic stair overhang)
            d.rectangle([20, 34, TS - 1, TS - 1], fill=st_dk, outline=st_out, width=4)
            # Stone brick courses & shadow under overhang
            d.rectangle([24, 38, TS - 1, 50], fill=st_sh)
            d.line([(24, 82), (TS - 1, 82)], fill=st_sh, width=4)
            d.line([(74, 38), (74, 82)], fill=st_sh, width=4)
            # Thick overhanging Gothic stone tread slab on top (no right border so it joins 0x0A seamlessly!)
            d.rectangle([0, 2, TS - 1, 36], fill=st_mid)
            d.line([(0, 2), (TS - 1, 2)], fill=st_out, width=4)
            d.line([(0, 2), (0, 36)], fill=st_out, width=4)
            d.line([(0, 36), (TS - 1, 36)], fill=st_out, width=4)
            d.line([(64, 4), (64, 34)], fill=st_sh, width=4)
        elif tid == 0x0A:  # Left-descending: BACK half (tread continuation + diagonal stone underside)
            # Diagonal solid stone underside connecting (127, 26) -> (0, 127)
            d.polygon([(0, 34), (TS - 1, 34), (TS - 1, 36), (0, TS - 1)], fill=st_dk, outline=st_out)
            d.line([(0, 38), (112, 38)], fill=st_sh, width=8)
            d.line([(0, 82), (62, 82)], fill=st_sh, width=4)
            d.line([(46, 38), (46, 94)], fill=st_sh, width=4)
            d.line([(TS - 1, 34), (0, TS - 1)], fill=st_out, width=5)
            # Seamless top stone tread slab continuing from 0x09
            d.rectangle([0, 2, TS - 1, 36], fill=st_mid)
            d.line([(0, 2), (TS - 1, 2)], fill=st_out, width=4)
            d.line([(TS - 1, 2), (TS - 1, 36)], fill=st_out, width=4)
            d.line([(0, 36), (TS - 1, 36)], fill=st_out, width=4)
            d.line([(64, 4), (64, 34)], fill=st_sh, width=4)
        elif tid == 0x0B:  # Right-descending: BACK half (tread continuation + diagonal stone underside)
            d.polygon([(0, 34), (TS - 1, 34), (TS - 1, TS - 1), (0, 36)], fill=st_dk, outline=st_out)
            d.line([(16, 38), (TS - 1, 38)], fill=st_sh, width=8)
            d.line([(66, 82), (TS - 1, 82)], fill=st_sh, width=4)
            d.line([(82, 38), (82, 94)], fill=st_sh, width=4)
            d.line([(0, 34), (TS - 1, TS - 1)], fill=st_out, width=5)
            d.rectangle([0, 2, TS - 1, 36], fill=st_mid)
            d.line([(0, 2), (TS - 1, 2)], fill=st_out, width=4)
            d.line([(0, 2), (0, 36)], fill=st_out, width=4)
            d.line([(0, 36), (TS - 1, 36)], fill=st_out, width=4)
            d.line([(64, 4), (64, 34)], fill=st_sh, width=4)
        else:  # 0x0C: Right-descending: FRONT half (overhanging stone tread + vertical masonry riser)
            d.rectangle([0, 34, TS - 21, TS - 1], fill=st_dk, outline=st_out, width=4)
            d.rectangle([0, 38, TS - 25, 50], fill=st_sh)
            d.line([(0, 82), (TS - 25, 82)], fill=st_sh, width=4)
            d.line([(54, 38), (54, 82)], fill=st_sh, width=4)
            d.rectangle([0, 2, TS - 1, 36], fill=st_mid)
            d.line([(0, 2), (TS - 1, 2)], fill=st_out, width=4)
            d.line([(TS - 1, 2), (TS - 1, 36)], fill=st_out, width=4)
            d.line([(0, 36), (TS - 1, 36)], fill=st_out, width=4)
            d.line([(64, 4), (64, 34)], fill=st_sh, width=4)
        save_tile(tid, im)

    # 0x0D..0x0F: Brass Fireman Slide Pole (Top, Mid, Bot)
    for tid in (0x0D, 0x0E, 0x0F):
        im = Image.new("RGBA", (TS, TS), (0, 0, 0, 0))
        d = ImageDraw.Draw(im)
        if tid == 0x0D:
            d.rectangle([0, 4, TS - 1, 28], fill=(102, 112, 132, 255), outline=(22, 24, 34, 255), width=4)
            d.ellipse([44, 6, 84, 34], fill=(244, 198, 72, 255), outline=(88, 58, 14, 255), width=4)
        y0 = 24 if tid == 0x0D else 0
        y1 = 104 if tid == 0x0F else TS
        d.rectangle([52, y0, 76, y1], fill=(216, 166, 48, 255), outline=(74, 48, 12, 255), width=4)
        d.rectangle([57, y0, 64, y1], fill=(255, 236, 148, 255))
        if tid == 0x0F:
            d.rounded_rectangle([32, 98, 96, 124], radius=8, fill=(116, 124, 144, 255), outline=(24, 26, 36, 255), width=4)
        save_tile(tid, im)

    # 0x10..0x11: Crystalline Slippery Ice Floor
    for tid in (0x10, 0x11):
        im = Image.new("RGBA", (TS, TS), (0, 0, 0, 0))
        d = ImageDraw.Draw(im)
        d.rectangle([0, 4, TS - 1, TS - 1], fill=(108, 206, 248, 255), outline=(34, 96, 142, 255), width=4)
        d.rectangle([4, 6, TS - 5, 26], fill=(212, 248, 255, 255))
        d.polygon([(18, 28), (54, 28), (30, 112), (8, 112)], fill=(172, 236, 255, 195))
        d.polygon([(78, 28), (108, 28), (88, 112), (66, 112)], fill=(154, 228, 255, 175))
        d.rectangle([4, TS - 16, TS - 5, TS - 5], fill=(58, 142, 198, 255))
        save_tile(tid, im)

    # 0x12 (Lit Bulb) & 0x5A (Unlit Bulb)
    for tid, lit in [(0x12, True), (0x5A, False)]:
        im = Image.new("RGBA", (TS, TS), (0, 0, 0, 0))
        d = ImageDraw.Draw(im)
        # Base platform
        d.rectangle([0, 86, TS - 1, TS - 1], fill=(86, 94, 114, 255), outline=(20, 22, 32, 255), width=4)
        d.rectangle([44, 68, 84, 92], fill=(162, 148, 96, 255), outline=(44, 36, 20, 255), width=4)
        # Glass bulb
        col = (255, 236, 96, 255) if lit else (84, 94, 108, 210)
        hi  = (255, 255, 228, 255) if lit else (138, 148, 162, 180)
        d.ellipse([28, 8, 100, 78], fill=col, outline=(52, 42, 18, 255), width=5)
        d.ellipse([42, 18, 72, 48], fill=hi)
        if lit:
            d.line([52, 58, 64, 34, 76, 58], fill=(255, 128, 32, 255), width=5)
        save_tile(tid, im)

    # 0x13..0x19: The 7 Ordered Monster Bones (Authentic Amstrad CPC full-skeleton silhouettes!)
    bone_col = (248, 244, 232, 255)
    bone_hi  = (255, 255, 250, 255)
    bone_sh  = (186, 178, 162, 255)
    bone_out = (26, 22, 28, 255)
    for tid in range(0x13, 0x1A):
        im = Image.new("RGBA", (TS, TS), (0, 0, 0, 0))
        d = ImageDraw.Draw(im)
        if tid == 0x13:  # 1. SKULL
            d.ellipse([22, 6, 106, 86], fill=bone_col, outline=bone_out, width=6)
            d.ellipse([34, 16, 74, 42], fill=bone_hi)
            d.rounded_rectangle([38, 70, 90, 118], radius=10, fill=bone_col, outline=bone_out, width=6)
            # Deep dark eye sockets & nasal cavity
            d.ellipse([34, 38, 58, 64], fill=(18, 16, 26, 255))
            d.ellipse([70, 38, 94, 64], fill=(18, 16, 26, 255))
            d.polygon([(64, 58), (55, 76), (73, 76)], fill=(24, 20, 30, 255))
            # Grinning teeth
            d.line([(44, 96), (84, 96)], fill=bone_out, width=5)
            for tx in (52, 64, 76):
                d.line([(tx, 86), (tx, 112)], fill=bone_out, width=4)
        elif tid == 0x14:  # 2. LEFT RIBS (spine on right, ribs arching left + left shoulder/upper arm)
            # Spine column on right edge
            d.rectangle([98, 10, 124, 120], fill=bone_sh, outline=bone_out, width=5)
            # Collarbone + Left upper arm descending along left edge
            d.line([(106, 20), (36, 22), (18, 66), (12, 120)], fill=bone_out, width=26)
            d.line([(106, 20), (36, 22), (18, 66), (12, 120)], fill=bone_col, width=14)
            # 4 curved left ribs sweeping from spine
            for ry in (36, 60, 84, 106):
                d.rounded_rectangle([38, ry, 116, ry + 15], radius=7, fill=bone_col, outline=bone_out, width=4)
        elif tid == 0x15:  # 3. RIGHT RIBS (spine on left, ribs arching right + right shoulder/upper arm)
            # Spine column on left edge
            d.rectangle([4, 10, 30, 120], fill=bone_sh, outline=bone_out, width=5)
            # Collarbone + Right upper arm descending along right edge
            d.line([(22, 20), (92, 22), (110, 66), (116, 120)], fill=bone_out, width=26)
            d.line([(22, 20), (92, 22), (110, 66), (116, 120)], fill=bone_col, width=14)
            # 4 curved right ribs sweeping from spine
            for ry in (36, 60, 84, 106):
                d.rounded_rectangle([12, ry, 90, ry + 15], radius=7, fill=bone_col, outline=bone_out, width=4)
        elif tid == 0x16:  # 4. LEFT ARM & HAND (forearm + splayed skeletal hand on left + left pelvis on right)
            # Left forearm & wrist
            d.line([(28, 6), (28, 68)], fill=bone_out, width=26)
            d.line([(28, 6), (28, 68)], fill=bone_col, width=14)
            # Splayed skeletal hand & 3 distinct fingers!
            d.rounded_rectangle([10, 60, 48, 86], radius=8, fill=bone_col, outline=bone_out, width=5)
            for fx in (12, 28, 44):
                d.line([(fx, 80), (fx, 118)], fill=bone_out, width=12)
                d.line([(fx, 80), (fx, 114)], fill=bone_col, width=6)
            # Left hip / pelvis bone on right side (connects to ribs & left leg)
            d.rounded_rectangle([68, 18, 124, 62], radius=14, fill=bone_col, outline=bone_out, width=5)
            d.ellipse([80, 28, 106, 52], fill=(24, 20, 30, 255))
            d.line([(96, 58), (96, 122)], fill=bone_out, width=26)
            d.line([(96, 58), (96, 122)], fill=bone_col, width=14)
        elif tid == 0x17:  # 5. RIGHT ARM & HAND (right pelvis on left + forearm & skeletal hand on right)
            # Right forearm & wrist
            d.line([(100, 6), (100, 68)], fill=bone_out, width=26)
            d.line([(100, 6), (100, 68)], fill=bone_col, width=14)
            # Splayed skeletal hand & 3 distinct fingers!
            d.rounded_rectangle([80, 60, 118, 86], radius=8, fill=bone_col, outline=bone_out, width=5)
            for fx in (84, 100, 116):
                d.line([(fx, 80), (fx, 118)], fill=bone_out, width=12)
                d.line([(fx, 80), (fx, 114)], fill=bone_col, width=6)
            # Right hip / pelvis bone on left side
            d.rounded_rectangle([4, 18, 60, 62], radius=14, fill=bone_col, outline=bone_out, width=5)
            d.ellipse([22, 28, 48, 52], fill=(24, 20, 30, 255))
            d.line([(32, 58), (32, 122)], fill=bone_out, width=26)
            d.line([(32, 58), (32, 122)], fill=bone_col, width=14)
        elif tid == 0x18:  # 6. LEFT LEG & FOOT (vertical shin bone + foot pointing LEFT)
            d.line([(88, 6), (88, 104)], fill=bone_out, width=28)
            d.line([(88, 6), (88, 104)], fill=bone_col, width=16)
            # Kneecap joint
            d.ellipse([72, 36, 104, 62], fill=bone_hi, outline=bone_out, width=5)
            # Distinct skeletal foot pointing LEFT!
            d.rounded_rectangle([20, 94, 104, 122], radius=12, fill=bone_col, outline=bone_out, width=5)
            d.ellipse([18, 98, 42, 120], fill=bone_hi, outline=bone_out, width=4)
        else:  # 0x19: 7. RIGHT LEG & FOOT (vertical shin bone + foot pointing RIGHT)
            d.line([(40, 6), (40, 104)], fill=bone_out, width=28)
            d.line([(40, 6), (40, 104)], fill=bone_col, width=16)
            # Kneecap joint
            d.ellipse([24, 36, 56, 62], fill=bone_hi, outline=bone_out, width=5)
            # Distinct skeletal foot pointing RIGHT!
            d.rounded_rectangle([24, 94, 108, 122], radius=12, fill=bone_col, outline=bone_out, width=5)
            d.ellipse([86, 98, 110, 120], fill=bone_hi, outline=bone_out, width=4)
        save_tile(tid, im)

    # 0x36..0x39: Even-level Detonator Plunger (4 depression frames!)
    for f in range(4):
        im = Image.new("RGBA", (TS, TS), (0, 0, 0, 0))
        d = ImageDraw.Draw(im)
        drop = f * 16
        # Handle T-bar
        d.rectangle([56, 16 + drop, 72, 74], fill=(196, 206, 224, 255), outline=(28, 32, 44, 255), width=4)
        d.rounded_rectangle([20, 8 + drop, 108, 28 + drop], radius=8, fill=(238, 66, 54, 255), outline=(74, 16, 14, 255), width=4)
        # Wooden/brass detonator box
        d.rounded_rectangle([18, 66, 110, 124], radius=8, fill=(156, 94, 46, 255), outline=(44, 24, 12, 255), width=5)
        d.rectangle([28, 76, 100, 92], fill=(238, 198, 72, 255), outline=(66, 44, 12, 255), width=3)
        save_tile(0x36 + f, im)

    # 0x57: Pneumatic Jet-Boost Pad
    im = Image.new("RGBA", (TS, TS), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    d.rectangle([0, 72, TS - 1, TS - 1], fill=(82, 92, 114, 255), outline=(20, 22, 32, 255), width=4)
    d.polygon([(14, 72), (64, 18), (114, 72)], fill=(68, 212, 255, 240), outline=(18, 64, 96, 255))
    d.polygon([(34, 72), (64, 34), (94, 72)], fill=(196, 248, 255, 255))
    save_tile(0x57, im)

    # 0x58..0x59: Bubbling Radioactive Emerald Slime
    for tid, ph in [(0x58, 0), (0x59, 1)]:
        im = Image.new("RGBA", (TS, TS), (0, 0, 0, 0))
        d = ImageDraw.Draw(im)
        d.rectangle([0, 44, TS - 1, TS - 1], fill=(42, 196, 78, 245), outline=(14, 78, 32, 255), width=4)
        d.rectangle([4, 48, TS - 5, 68], fill=(122, 255, 118, 255))
        bx = 34 if ph == 0 else 86
        by = 28 if ph == 0 else 36
        d.ellipse([bx - 16, by - 16, bx + 16, by + 16], fill=(154, 255, 134, 255), outline=(24, 98, 38, 255), width=4)
        d.ellipse([bx - 6, by - 10, bx + 4, by], fill=(240, 255, 232, 255))
        save_tile(tid, im)

def make_professor():
    """Authentic Amstrad CPC Professor Stein in crisp white lab coat, round spectacles, wild grey hair!"""
    def draw_prof(facing_r, step, mode="walk"):
        im = Image.new("RGBA", (256, 256), (0, 0, 0, 0))
        d = ImageDraw.Draw(im)
        bob = -8 if (mode == "walk" and step in (1, 3)) else 0
        # Shadow
        if mode == "walk":
            d.ellipse([66, 224, 190, 248], fill=(0, 0, 0, 95))

        # Legs & dark boots
        leg_swing = [-22, 0, 22, 0][step % 4] if mode == "walk" else (18 if mode == "jump" else 0)
        lx1, lx2 = 104 - leg_swing, 152 + leg_swing
        ly = 232 if mode == "walk" else 214
        d.line([(114, 178 + bob), (lx1, ly)], fill=(44, 48, 66, 255), width=18)
        d.line([(142, 178 + bob), (lx2, ly)], fill=(34, 38, 54, 255), width=18)
        d.rounded_rectangle([lx1 - 16, ly - 10, lx1 + 20, ly + 12], radius=6, fill=(26, 24, 34, 255))
        d.rounded_rectangle([lx2 - 16, ly - 10, lx2 + 20, ly + 12], radius=6, fill=(26, 24, 34, 255))

        # Crisp White Mad-Scientist Lab Coat!
        d.polygon([(82, 102 + bob), (174, 102 + bob), (192, 198 + bob), (64, 198 + bob)],
                  fill=(244, 246, 252, 255), outline=(48, 56, 74, 255))
        # Coat shading & lapels + crimson bowtie
        d.polygon([(86, 106 + bob), (118, 106 + bob), (104, 194 + bob), (70, 194 + bob)], fill=(214, 222, 236, 255))
        d.line([(128, 118 + bob), (128, 196 + bob)], fill=(120, 130, 152, 255), width=5)
        for by in (138, 162, 184):
            d.ellipse([132, by + bob - 4, 140, by + bob + 4], fill=(64, 72, 92, 255))
        d.polygon([(112, 108 + bob), (128, 118 + bob), (144, 108 + bob), (144, 126 + bob), (128, 118 + bob), (112, 126 + bob)],
                  fill=(218, 42, 54, 255))

        # Arms
        if mode == "jump":
            d.line([(86, 118), (48, 72)], fill=(242, 244, 252, 255), width=22)
            d.line([(170, 118), (208, 72)], fill=(242, 244, 252, 255), width=22)
            d.ellipse([36, 58, 62, 84], fill=(248, 202, 168, 255), outline=(72, 46, 36, 255), width=3)
            d.ellipse([194, 58, 220, 84], fill=(248, 202, 168, 255), outline=(72, 46, 36, 255), width=3)
        elif mode == "slide":
            d.line([(86, 120), (124, 108)], fill=(242, 244, 252, 255), width=22)
            d.line([(170, 120), (132, 108)], fill=(242, 244, 252, 255), width=22)
            d.ellipse([114, 96, 142, 122], fill=(248, 202, 168, 255), outline=(72, 46, 36, 255), width=3)
        else:
            asw = leg_swing
            d.line([(88, 118 + bob), (68 + asw, 162 + bob)], fill=(238, 242, 250, 255), width=20)
            d.line([(168, 118 + bob), (188 - asw, 162 + bob)], fill=(238, 242, 250, 255), width=20)
            d.ellipse([56 + asw, 152 + bob, 80 + asw, 176 + bob], fill=(248, 202, 168, 255), outline=(72, 46, 36, 255), width=3)
            d.ellipse([176 - asw, 152 + bob, 200 - asw, 176 + bob], fill=(248, 202, 168, 255), outline=(72, 46, 36, 255), width=3)

        # Wild mad-scientist silver-grey hair tufts
        for hx, hy, hr in [(82, 54, 24), (174, 54, 24), (96, 34, 22), (160, 34, 22), (128, 28, 24)]:
            d.ellipse([hx - hr, hy + bob - hr, hx + hr, hy + bob + hr], fill=(198, 206, 218, 255), outline=(66, 74, 92, 255), width=4)

        # Head & expressive face
        d.ellipse([86, 36 + bob, 170, 112 + bob], fill=(250, 206, 172, 255), outline=(78, 52, 38, 255), width=4)
        # Round spectacles
        ex = 142 if facing_r else 114
        ex2 = 114 if facing_r else 142
        d.ellipse([ex - 16, 56 + bob, ex + 16, 86 + bob], fill=(214, 244, 255, 255), outline=(36, 42, 58, 255), width=5)
        d.ellipse([ex2 - 14, 58 + bob, ex2 + 14, 84 + bob], fill=(214, 244, 255, 255), outline=(36, 42, 58, 255), width=5)
        d.ellipse([ex - 5, 66 + bob, ex + 7, 78 + bob], fill=(20, 24, 38, 255))
        d.ellipse([ex2 - 5, 66 + bob, ex2 + 6, 78 + bob], fill=(20, 24, 38, 255))
        # Mustache
        d.ellipse([104, 86 + bob, 152, 102 + bob], fill=(218, 224, 234, 255), outline=(88, 94, 108, 255), width=3)

        return im

    for f in range(4):
        save_spr(f"prof_r_{f}", draw_prof(True, f, "walk"), 64, 64)
        save_spr(f"prof_l_{f}", draw_prof(False, f, "walk"), 64, 64)
    save_spr("prof_jump_r", draw_prof(True, 0, "jump"), 64, 64)
    save_spr("prof_jump_l", draw_prof(False, 0, "jump"), 64, 64)
    save_spr("prof_slide",  draw_prof(True, 0, "slide"), 64, 64)

def make_enemies():
    """9 distinct Gothic dungeon patrol creatures x 8 frames (4 right, 4 left) at 64x32."""
    specs = [
        (0x00, "bat",      (132, 72, 168),  (255, 86, 86)),   # Vampire Bat
        (0x08, "spider",   (72, 68, 92),    (255, 212, 64)),  # Dungeon Tarantula
        (0x10, "ghost",    (194, 232, 255), (56, 224, 255)),  # Crypt Phantom
        (0x18, "rat",      (148, 114, 92),  (255, 128, 128)), # Lab Sewer Rat
        (0x20, "skull",    (238, 230, 206), (112, 255, 134)), # Floating Skull
        (0x28, "slime",    (68, 218, 98),   (255, 242, 104)), # Acid Crawler
        (0x30, "spark",    (96, 226, 255),  (255, 255, 180)), # Tesla Orb
        (0x38, "gargoyle", (142, 148, 168), (255, 96, 68)),   # Stone Imp
        (0x40, "hand",     (228, 188, 152), (176, 56, 62)),   # Crawling Hand
    ]
    W, H = 256, 128
    for et, kind, col, eye in specs:
        for f in range(8):
            facing_r = (f < 4)
            step = f % 4
            im = Image.new("RGBA", (W, H), (0, 0, 0, 0))
            d = ImageDraw.Draw(im)
            bob = int(math.sin(step * math.pi * 0.5) * 10)
            cx, cy = 128, 66 + bob
            if kind == "bat":
                wy = -24 if step in (0, 1) else 22
                d.polygon([(cx, cy), (26, cy + wy), (56, cy + 28), (cx, cy + 16)], fill=col + (255,), outline=(28, 16, 44, 255))
                d.polygon([(cx, cy), (230, cy + wy), (200, cy + 28), (cx, cy + 16)], fill=col + (255,), outline=(28, 16, 44, 255))
                d.ellipse([cx - 32, cy - 28, cx + 32, cy + 28], fill=col + (255,), outline=(28, 16, 44, 255), width=5)
            elif kind == "spider":
                for side in (-1, 1):
                    for li in range(3):
                        ang = (li - 1) * 0.42 + (0.18 if (step + li) % 2 == 0 else -0.18)
                        x2 = cx + side * int(96 * math.cos(ang))
                        y2 = cy + 26 + int(34 * math.sin(ang))
                        d.line([(cx, cy), (cx + side * 52, cy - 18), (x2, y2)], fill=(32, 28, 44, 255), width=11)
                d.ellipse([cx - 46, cy - 30, cx + 46, cy + 30], fill=col + (255,), outline=(18, 16, 26, 255), width=5)
            elif kind == "ghost":
                d.ellipse([cx - 48, cy - 42, cx + 48, cy + 28], fill=col + (225,), outline=(86, 134, 178, 255), width=4)
                tail = -18 if facing_r else 18
                d.polygon([(cx - 46, cy + 4), (cx + 46, cy + 4), (cx + tail + 34, cy + 46), (cx + tail, cy + 32), (cx + tail - 34, cy + 46)],
                          fill=col + (200,))
            elif kind == "rat":
                d.ellipse([cx - 56, cy - 22, cx + 56, cy + 34], fill=col + (255,), outline=(48, 32, 24, 255), width=5)
                tx = cx - 56 if facing_r else cx + 56
                d.line([(tx, cy + 12), (tx + (-44 if facing_r else 44), cy - 8 + bob)], fill=(214, 152, 148, 255), width=8)
                nx = cx + 54 if facing_r else cx - 54
                d.ellipse([nx - 10, cy, nx + 10, cy + 18], fill=(255, 138, 154, 255))
            elif kind == "skull":
                d.ellipse([cx - 42, cy - 42, cx + 42, cy + 30], fill=col + (255,), outline=(44, 38, 34, 255), width=5)
                d.rounded_rectangle([cx - 26, cy + 14, cx + 26, cy + 42], radius=6, fill=col + (255,), outline=(44, 38, 34, 255), width=4)
            elif kind == "slime":
                sq = 12 if step % 2 == 0 else -10
                d.ellipse([cx - 64 - sq, cy - 28 + sq // 2, cx + 64 + sq, cy + 42], fill=col + (255,), outline=(18, 86, 34, 255), width=5)
                d.ellipse([cx - 38, cy - 16 + sq // 2, cx + 10, cy + 4], fill=(176, 255, 178, 210))
            elif kind == "spark":
                for k in range(8):
                    a = k * math.pi / 4.0 + step * 0.4
                    d.line([(cx, cy), (cx + int(math.cos(a) * 58), cy + int(math.sin(a) * 44))], fill=eye + (235,), width=7)
                d.ellipse([cx - 32, cy - 32, cx + 32, cy + 32], fill=col + (255,), outline=(255, 255, 255, 255), width=5)
            elif kind == "gargoyle":
                d.polygon([(cx - 56, cy - 18), (cx - 10, cy), (cx - 48, cy + 28)], fill=(104, 108, 128, 255))
                d.polygon([(cx + 56, cy - 18), (cx + 10, cy), (cx + 48, cy + 28)], fill=(104, 108, 128, 255))
                d.rounded_rectangle([cx - 36, cy - 34, cx + 36, cy + 34], radius=14, fill=col + (255,), outline=(34, 36, 48, 255), width=5)
            else:  # Crawling Hand
                for fi in range(4):
                    fx = cx - 40 + fi * 26
                    fy = cy + 36 - (16 if (fi + step) % 2 == 0 else 0)
                    d.line([(fx, cy), (fx, fy)], fill=col + (255,), width=16)
                d.rounded_rectangle([cx - 48, cy - 24, cx + 48, cy + 16], radius=14, fill=col + (255,), outline=(76, 44, 36, 255), width=5)

            # Glowing eyes facing movement direction
            if kind != "spark":
                ex = cx + (14 if facing_r else -14)
                d.ellipse([ex - 16, cy - 12, ex - 2, cy + 2], fill=eye + (255,))
                d.ellipse([ex + 4,  cy - 12, ex + 18, cy + 2], fill=eye + (255,))
            save_spr(f"enemy_{et:02X}_{f}", im, 64, 32)

def make_monster_and_props():
    """Frankenstein's Monster (throwing frames + slab reanimation sprite) & boulder."""
    def draw_monster(throw_pose, w_px=192, h_px=256):
        im = Image.new("RGBA", (w_px, h_px), (0, 0, 0, 0))
        d = ImageDraw.Draw(im)
        cx = w_px // 2
        # Heavy boots & torn trousers
        d.rectangle([cx - 42, 184, cx - 10, 246], fill=(54, 48, 68, 255), outline=(18, 16, 24, 255), width=4)
        d.rectangle([cx + 10, 184, cx + 42, 246], fill=(54, 48, 68, 255), outline=(18, 16, 24, 255), width=4)
        # Broad dark tattered coat torso
        d.polygon([(cx - 56, 88), (cx + 56, 88), (cx + 46, 192), (cx - 46, 192)],
                  fill=(44, 52, 66, 255), outline=(16, 18, 26, 255))
        d.polygon([(cx - 22, 92), (cx + 22, 92), (cx + 16, 178), (cx - 16, 178)], fill=(78, 96, 84, 255))
        # Arms (raised when throwing!)
        ay = 48 if throw_pose else 148
        d.line([(cx - 52, 102), (cx - 82, ay)], fill=(44, 52, 66, 255), width=26)
        d.line([(cx + 52, 102), (cx + 82, ay)], fill=(44, 52, 66, 255), width=26)
        d.ellipse([cx - 94, ay - 14, cx - 68, ay + 14], fill=(104, 198, 92, 255), outline=(28, 68, 26, 255), width=4)
        d.ellipse([cx + 68, ay - 14, cx + 94, ay + 14], fill=(104, 198, 92, 255), outline=(28, 68, 26, 255), width=4)
        # Neck bolts!
        d.rectangle([cx - 46, 72, cx + 46, 86], fill=(192, 206, 224, 255), outline=(38, 44, 58, 255), width=3)
        # Iconic flat-top green stitched head
        d.rounded_rectangle([cx - 34, 18, cx + 34, 84], radius=10, fill=(104, 204, 92, 255), outline=(24, 68, 24, 255), width=5)
        d.rectangle([cx - 36, 12, cx + 36, 32], fill=(24, 26, 34, 255))
        # Glowing yellow eyes + forehead stitches
        d.ellipse([cx - 22, 42, cx - 6, 56], fill=(255, 236, 92, 255))
        d.ellipse([cx + 6,  42, cx + 22, 56], fill=(255, 236, 92, 255))
        d.line([cx - 20, 34, cx + 20, 34], fill=(32, 48, 32, 255), width=3)
        d.line([cx - 18, 68, cx + 18, 68], fill=(24, 48, 26, 255), width=4)
        return im

    save_spr("monster_0", draw_monster(False, 192, 256), 96, 128)
    save_spr("monster_1", draw_monster(True,  192, 256), 96, 128)
    save_spr("monster_slab", draw_monster(False, 128, 256), 64, 128)

    # Thrown Craggy Boulder / Lab Weight
    im = Image.new("RGBA", (128, 128), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    d.polygon([(34, 14), (94, 18), (114, 58), (98, 108), (42, 114), (14, 72)],
              fill=(136, 132, 148, 255), outline=(28, 26, 38, 255))
    d.polygon([(38, 22), (82, 24), (72, 56), (28, 52)], fill=(184, 182, 202, 255))
    d.line([46, 56, 86, 86], fill=(64, 62, 78, 255), width=5)
    save_spr("thrown_obj", im, 32, 32)

def make_top_lab_header():
    """1280x160 Gothic Top Laboratory Header (Professor's starting ledge, giant brass switch, Tesla coils & operating slab)."""
    W, H = 1280, 160
    im = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)

    # Dark Gothic vaulted ceiling trim
    d.rectangle([0, 0, W, 14], fill=(22, 24, 36, 245))
    d.line([0, 14, W, 14], fill=(82, 92, 118, 255), width=3)

    # Left starting balcony floor (cols 0..4 => x 0..160, y 128..160)
    d.rectangle([0, 128, 164, 160], fill=(92, 102, 124, 255), outline=(22, 24, 34, 255), width=3)
    d.rectangle([4, 130, 160, 138], fill=(148, 160, 188, 255))

    # Central lab walkway (cols 9..28 => x 288..928, y 128..160)
    d.rectangle([288, 128, 928, 160], fill=(92, 102, 124, 255), outline=(22, 24, 34, 255), width=3)
    d.rectangle([292, 130, 924, 138], fill=(148, 160, 188, 255))

    # Giant Brass Knife-Switch at x=896 (logical x=224 => 224*4 = 896)
    sx = 896
    d.rounded_rectangle([sx - 28, 72, sx + 28, 128], radius=8, fill=(76, 82, 102, 255), outline=(24, 26, 38, 255), width=3)
    d.line([(sx, 114), (sx - 18, 52)], fill=(238, 198, 72, 255), width=9)
    d.ellipse([sx - 28, 40, sx - 8, 60], fill=(242, 68, 58, 255), outline=(74, 18, 16, 255), width=3)

    # Twin Copper Tesla Coils flanking the Operating Slab (slab sits around x=992..1056)
    for cx in (948, 1100):
        d.rectangle([cx - 12, 42, cx + 12, 152], fill=(176, 112, 54, 255), outline=(48, 28, 14, 255), width=3)
        for ry in range(52, 144, 14):
            d.line([cx - 14, ry, cx + 14, ry], fill=(238, 184, 104, 255), width=4)
        d.ellipse([cx - 22, 18, cx + 22, 50], fill=(112, 246, 255, 235), outline=(36, 124, 148, 255), width=4)

    # Stone Operating Slab pedestal (around x=972..1076)
    d.rounded_rectangle([976, 136, 1072, 160], radius=6, fill=(104, 112, 132, 255), outline=(24, 26, 36, 255), width=3)
    d.rectangle([982, 138, 1066, 144], fill=(168, 178, 202, 255))

    # Decorative bubbling laboratory flasks on central bench
    for fx, fc in [(420, (82, 244, 128)), (460, (112, 212, 255)), (760, (238, 96, 224))]:
        d.ellipse([fx - 14, 96, fx + 14, 126], fill=fc + (215,), outline=(218, 236, 248, 255), width=3)
        d.rectangle([fx - 5, 82, fx + 5, 100], fill=(218, 236, 248, 210))

    im.save(os.path.join(BG_DIR, "top_lab_ultimate.png"))

if __name__ == "__main__":
    make_tiles()
    make_professor()
    make_enemies()
    make_monster_and_props()
    make_top_lab_header()
    print("Generated all 4x-supersampled Ultimate tiles, sprites, and top lab header!")
