#!/usr/bin/env python3
"""
Sorcery Ultra — Ultimate Edition 96x96 Realistic 32-Bit Sprite Generator!
Renders ALL 96 sprites (0x00..0x5F) natively at 4x supersampling (384x384 -> 96x96 Lanczos)
with smooth 3D shading, metallic/glass specular highlights, wood grain, cloth folds,
and crisp symmetrical geometry — ZERO pixelated retro upscales!
"""
import math
import os
from PIL import Image, ImageDraw, ImageFilter

OUT_SPR = "/home/dave/cpp_projects/SorceryUltra/assets/sprites"
os.makedirs(OUT_SPR, exist_ok=True)

S = 4          # 4x supersampling factor
SZ = 96 * S    # 384x384 working canvas -> downsampled to 96x96

def new_canvas():
    return Image.new("RGBA", (SZ, SZ), (0, 0, 0, 0))

def finish(img, glow_pos=None, glow_rad=36, glow_rgb=(255, 220, 100), glow_a=85, outline=True):
    """Downsample 384x384 -> 96x96 with crisp Lanczos anti-aliasing, subtle rim outline, and optional glow."""
    small = img.resize((96, 96), Image.Resampling.LANCZOS)
    if outline:
        # Subtle dark anti-aliased drop-outline so sprites pop against any backdrop
        a = small.split()[3]
        dil = a.filter(ImageFilter.MaxFilter(3))
        out_layer = Image.new("RGBA", (96, 96), (14, 10, 22, 0))
        out_layer.putalpha(dil.point(lambda v: int(v * 0.82)))
        small = Image.alpha_composite(out_layer, small)
    if glow_pos is not None:
        gx, gy = glow_pos
        gl = Image.new("RGBA", (96, 96), (0, 0, 0, 0))
        gd = ImageDraw.Draw(gl)
        for r in range(glow_rad, 0, -2):
            t = 1.0 - r / float(glow_rad)
            al = int(glow_a * (t ** 2.0))
            gd.ellipse([gx - r, gy - r, gx + r, gy + r], fill=(glow_rgb[0], glow_rgb[1], glow_rgb[2], al))
        small = Image.alpha_composite(gl, small)
    return small

def draw_shaded_sphere(d, cx, cy, r, base_rgb, hi_rgb, sh_rgb):
    """Smooth 3D shaded sphere with top-left light source and bottom-right shadow."""
    steps = 22
    for i in range(steps):
        t = i / float(steps - 1)
        rr = r * (1.0 - t * 0.88)
        ox = cx - r * 0.28 * t
        oy = cy - r * 0.28 * t
        if t < 0.55:
            u = t / 0.55
            col = tuple(int(sh_rgb[k] + (base_rgb[k] - sh_rgb[k]) * u) for k in range(3))
        else:
            u = (t - 0.55) / 0.45
            col = tuple(int(base_rgb[k] + (hi_rgb[k] - base_rgb[k]) * u) for k in range(3))
        d.ellipse([ox - rr, oy - rr, ox + rr, oy + rr], fill=col + (255,))
    # Crisp specular glint
    sr = r * 0.16
    d.ellipse([cx - r * 0.42 - sr, cy - r * 0.42 - sr, cx - r * 0.42 + sr, cy - r * 0.42 + sr], fill=(255, 255, 255, 215))

def draw_star_poly(d, cx, cy, r_out, r_in, n, ang0, fill, outline=None, width=4):
    pts = []
    for i in range(n * 2):
        ang = ang0 + i * math.pi / n
        r = r_out if (i % 2 == 0) else r_in
        pts.append((cx + math.cos(ang) * r, cy + math.sin(ang) * r))
    d.polygon(pts, fill=fill, outline=outline)
    if outline and width > 1:
        d.line(pts + [pts[0]], fill=outline, width=width, joint="curve")

# =============================================================================
# 1. HERO SORCERER (0x1C..0x27) — Cover-Art Inspired, 4x Supersampled!
# =============================================================================
def draw_sorcerer(facing, frame):
    img = new_canvas()
    d = ImageDraw.Draw(img, "RGBA")
    bob = int(round(math.sin(frame * math.pi / 2.0) * 12.0))
    sway = int(round(math.cos(frame * math.pi / 2.0) * 12.0))

    # Flowing full-length royal lavender-purple floating robe (drapes all the way down — no feet!)
    wave1 = int(round(math.sin(frame * math.pi / 2.0) * 8.0))
    wave2 = int(round(math.cos(frame * math.pi / 2.0) * 8.0))
    robe = [
        (126, 192+bob), (258, 192+bob),
        (308+sway, 352+bob), (264+sway//2, 368+bob+wave1), (222, 360+bob+wave2),
        (192, 370+bob-wave1), (160, 360+bob+wave2), (118+sway//2, 368+bob+wave1),
        (76+sway, 352+bob)
    ]
    d.polygon(robe, fill=(138, 72, 188, 255))
    # Deep sculpted vertical robe folds & moonlit highlights
    d.polygon([(186, 206+bob), (236, 206+bob), (266+sway//2, 364+bob+wave1), (194, 366+bob-wave1)], fill=(90, 40, 136, 255))
    d.polygon([(130, 206+bob), (168, 206+bob), (122+sway//2, 364+bob+wave1), (82+sway, 352+bob)], fill=(184, 120, 236, 255))
    d.polygon([(242, 208+bob), (262, 208+bob), (304+sway, 352+bob), (274+sway//2, 364+bob+wave1)], fill=(112, 54, 162, 255))
    # Ornate billowing gold embroidered hem following the floating robe edge
    hem_pts = [
        (80+sway, 348+bob), (118+sway//2, 363+bob+wave1), (160, 355+bob+wave2),
        (192, 365+bob-wave1), (222, 355+bob+wave2), (264+sway//2, 363+bob+wave1),
        (304+sway, 348+bob)
    ]
    d.line(hem_pts, fill=(244, 198, 62, 255), width=12, joint="curve")
    d.line([(x, y - 4) for x, y in hem_pts], fill=(255, 242, 158, 255), width=4, joint="curve")
    # Gold waist sash
    d.rounded_rectangle([134, 248+bob, 250, 274+bob], radius=8, fill=(214, 160, 44, 255))
    d.line([(138, 254+bob), (246, 254+bob)], fill=(255, 236, 140, 255), width=6)

    # Mantle / collar
    d.ellipse([118, 174+bob, 266, 232+bob], fill=(166, 98, 218, 255))
    d.arc([124, 182+bob, 260, 232+bob], 0, 180, fill=(248, 206, 74, 255), width=8)

    # Sleeves & glowing magic hands
    if facing == 0:
        d.polygon([(128,200+bob),(62,232+bob+sway),(78,266+bob+sway),(144,240+bob)], fill=(150,84,200,255))
        d.polygon([(256,200+bob),(322,232+bob-sway),(306,266+bob-sway),(240,240+bob)], fill=(150,84,200,255))
        d.ellipse([46, 224+bob+sway, 88, 266+bob+sway], fill=(248, 204, 168, 255))
        d.ellipse([296, 224+bob-sway, 338, 266+bob-sway], fill=(248, 204, 168, 255))
        hx, hy = 67 // S, (245 + bob + sway) // S
    else:
        fx = 1 if facing > 0 else -1
        ax = 192 + fx * 106
        d.polygon([(192,200+bob),(ax,224+bob+sway),(ax-fx*16,258+bob+sway),(192,240+bob)], fill=(160,94,212,255))
        d.ellipse([ax-24, 216+bob+sway, ax+24, 262+bob+sway], fill=(248, 204, 168, 255))
        hx, hy = ax // S, (238 + bob + sway) // S

    # Head, warm chestnut hair & shaded face
    d.ellipse([142, 110+bob, 242, 200+bob], fill=(116, 62, 32, 255))
    fox = facing * 14
    d.ellipse([154+fox, 122+bob, 230+fox, 192+bob], fill=(248, 204, 168, 255))
    d.arc([158+fox, 126+bob, 226+fox, 188+bob], 200, 340, fill=(255, 226, 198, 255), width=6)
    if facing == 0:
        for ex in (176, 208):
            d.ellipse([ex-8, 148+bob, ex+8, 164+bob], fill=(28, 22, 38, 255))
            d.ellipse([ex-4, 150+bob, ex+1, 155+bob], fill=(255, 255, 255, 255))
    else:
        ex = 192 + facing * 22
        d.ellipse([ex-8, 148+bob, ex+8, 164+bob], fill=(28, 22, 38, 255))
        d.ellipse([ex-3, 150+bob, ex+2, 155+bob], fill=(255, 255, 255, 255))

    # Iconic Yellow-and-White Striped Pointed Wizard Hat + Glowing Aqua Pom-Pom
    htx = 192 - facing * 72 + sway
    hty = 24 + bob
    d.ellipse([94, 102+bob, 290, 148+bob], fill=(228, 182, 46, 255))
    d.arc([98, 104+bob, 286, 146+bob], 180, 360, fill=(255, 245, 160, 255), width=8)
    d.polygon([(126, 122+bob), (258, 122+bob), (htx, hty)], fill=(244, 198, 56, 255))
    for t0, t1 in [(0.22, 0.36), (0.50, 0.64), (0.76, 0.88)]:
        lx0 = 126 + (htx - 126) * t0; rx0 = 258 + (htx - 258) * t0; y0 = (122+bob) + (hty - (122+bob)) * t0
        lx1 = 126 + (htx - 126) * t1; rx1 = 258 + (htx - 258) * t1; y1 = (122+bob) + (hty - (122+bob)) * t1
        d.polygon([(lx0,y0),(rx0,y0),(rx1,y1),(lx1,y1)], fill=(245, 248, 255, 255))
    # Shaded right side of hat cone via proper alpha compositing
    sh = new_canvas(); sd = ImageDraw.Draw(sh)
    sd.polygon([(192, 122+bob), (258, 122+bob), (htx, hty)], fill=(120, 78, 16, 65))
    img = Image.alpha_composite(img, sh); d = ImageDraw.Draw(img)
    # Glowing aqua pom-pom
    draw_shaded_sphere(d, htx, hty, 22, (95, 238, 255), (240, 255, 255), (36, 152, 188))
    return finish(img, glow_pos=(hx, hy), glow_rad=18, glow_rgb=(110, 225, 255), glow_a=80)

# =============================================================================
# 2. ENEMIES (Mask, Ghost, Executioner, Eyeball, Boar) — 4x Supersampled!
# =============================================================================
def draw_mask(frame):
    img = new_canvas()
    d = ImageDraw.Draw(img)
    bob = int(round(math.sin(frame * math.pi / 2.0) * 14.0))
    pts = [(86, 62+bob), (298, 62+bob), (314, 208+bob), (252, 330+bob), (192, 356+bob), (132, 330+bob), (70, 208+bob)]
    d.polygon(pts, fill=(236, 182, 46, 255))
    # Crimson dramatic right half
    d.polygon([(192, 62+bob), (298, 62+bob), (314, 208+bob), (252, 330+bob), (192, 356+bob)], fill=(198, 48, 46, 255))
    # Sculpted gold highlight left half
    d.polygon([(102, 76+bob), (192, 76+bob), (192, 336+bob), (144, 312+bob), (86, 204+bob)], fill=(255, 224, 96, 255))
    # Ornate filigree forehead crest
    d.arc([114, 84+bob, 270, 150+bob], 180, 360, fill=(255, 245, 175, 255), width=8)
    # Recessed eyes with glowing cyan irises
    d.ellipse([110, 136+bob, 174, 182+bob], fill=(22, 12, 32, 255))
    d.ellipse([210, 136+bob, 274, 182+bob], fill=(22, 12, 32, 255))
    draw_shaded_sphere(d, 142, 159+bob, 16, (72, 238, 255), (235, 255, 255), (22, 118, 156))
    draw_shaded_sphere(d, 242, 159+bob, 16, (72, 238, 255), (235, 255, 255), (22, 118, 156))
    # Sculpted nose ridge & sinister grin
    d.polygon([(186, 170+bob), (198, 170+bob), (206, 228+bob), (178, 228+bob)], fill=(255, 235, 135, 210))
    d.arc([116, 214+bob, 268, 298+bob], 10, 170, fill=(24, 10, 22, 255), width=20)
    return finish(img, glow_pos=(48, 46), glow_rad=24, glow_rgb=(255, 195, 65), glow_a=65)

def draw_ghost(facing, frame):
    """Smooth, flowing 32-bit ethereal phantom wraith with billowing spectral cloak,
    swaying tattered tails, reaching wispy arms, hollow sockets, and glowing crimson eyes."""
    img = new_canvas()
    d = ImageDraw.Draw(img)
    bob = int(round(math.sin(frame * math.pi / 2.0) * 14.0))
    sway = int(round(math.cos(frame * math.pi / 2.0) * 18.0))
    fx = facing  # -1 left, 0 front, +1 right

    # 1. Outer translucent spectral cloak silhouette (smooth rounded dome + flowing billowing skirt)
    # Build smooth organic contour with undulating tattered ghostly bottom hem
    cloak = []
    # Top dome arc (from left shoulder over head to right shoulder)
    for i in range(19):
        ang = math.pi + (i / 18.0) * math.pi
        cx = 192 + fx * 10
        rx = 94
        ry = 98
        cloak.append((cx + math.cos(ang) * rx, 146 + bob + math.sin(ang) * ry))
    # Right flowing cloak edge curving down & trailing away from facing direction
    trail = -fx * 34
    cloak.append((288 + trail // 2 + sway // 2, 232 + bob))
    cloak.append((298 + trail + sway, 314 + bob))
    # 4 smooth swaying tattered ghost tails along the bottom!
    tail_x = [290, 250, 212, 174, 136, 98]
    for ti, tx in enumerate(tail_x):
        wy = 342 + bob + (22 if (ti % 2 == 0) else -18) + int(math.sin(frame * math.pi / 2.0 + ti * 1.3) * 12)
        cloak.append((tx + trail + sway, wy))
    # Left flowing cloak edge back up to left shoulder
    cloak.append((86 + trail + sway, 314 + bob))
    cloak.append((96 + trail // 2 + sway // 2, 232 + bob))
    d.polygon(cloak, fill=(138, 198, 238, 210))

    # 2. Inner luminous lavender-white spectral body & draped folds
    inner = []
    for i in range(17):
        ang = math.pi + (i / 16.0) * math.pi
        inner.append((192 + fx * 12 + math.cos(ang) * 76, 146 + bob + math.sin(ang) * 80))
    inner.append((266 + trail // 2 + sway // 2, 238 + bob))
    inner.append((244 + trail + sway, 316 + bob))
    inner.append((192 + trail + sway, 294 + bob))
    inner.append((140 + trail + sway, 316 + bob))
    inner.append((118 + trail // 2 + sway // 2, 238 + bob))
    d.polygon(inner, fill=(214, 218, 252, 225))

    # Soft glowing moonlit highlight on crown of head & upper shoulders
    hi_ov = new_canvas(); hd = ImageDraw.Draw(hi_ov)
    hd.ellipse([134 + fx * 8, 60 + bob, 246 + fx * 8, 152 + bob], fill=(248, 250, 255, 130))
    # Subtle vertical cloak shadow folds
    hd.polygon([(170 + fx * 6, 206 + bob), (194 + fx * 6, 206 + bob), (186 + trail + sway, 326 + bob), (154 + trail + sway, 320 + bob)],
               fill=(96, 118, 186, 85))
    hd.polygon([(216 + fx * 6, 206 + bob), (238 + fx * 6, 206 + bob), (242 + trail + sway, 324 + bob), (212 + trail + sway, 318 + bob)],
               fill=(96, 118, 186, 85))
    img = Image.alpha_composite(img, hi_ov)
    d = ImageDraw.Draw(img)

    # 3. Expressive reaching wispy spectral arms!
    arm_bob = int(round(math.sin(frame * math.pi / 2.0 + 1.0) * 14.0))
    if fx == 0:
        d.line([(114, 194 + bob), (56, 174 + bob + arm_bob)], fill=(176, 216, 248, 220), width=26)
        d.line([(270, 194 + bob), (328, 174 + bob - arm_bob)], fill=(176, 216, 248, 220), width=26)
        d.ellipse([42, 160 + bob + arm_bob, 72, 190 + bob + arm_bob], fill=(224, 240, 255, 225))
        d.ellipse([312, 160 + bob - arm_bob, 342, 190 + bob - arm_bob], fill=(224, 240, 255, 225))
    else:
        ax = 192 + fx * 124
        d.line([(192 + fx * 54, 192 + bob), (ax, 178 + bob + arm_bob)], fill=(182, 220, 250, 225), width=28)
        d.ellipse([ax - 16, 162 + bob + arm_bob, ax + 16, 194 + bob + arm_bob], fill=(230, 244, 255, 230))

    # 4. Dark hollow eye sockets, glowing fiery crimson eyes & spooky wailing mouth
    ex = 192 + fx * 30
    ey = 132 + bob
    # Hollow sockets
    d.ellipse([ex - 44, ey - 18, ex - 10, ey + 16], fill=(26, 14, 46, 235))
    d.ellipse([ex + 10, ey - 18, ex + 44, ey + 16], fill=(26, 14, 46, 235))
    # Glowing crimson-amber eyes
    draw_shaded_sphere(d, ex - 26, ey, 11, (255, 42, 54), (255, 230, 190), (146, 10, 22))
    draw_shaded_sphere(d, ex + 26, ey, 11, (255, 42, 54), (255, 230, 190), (146, 10, 22))
    # Spooky open wailing mouth
    d.ellipse([ex - 20, ey + 28, ex + 20, ey + 72], fill=(24, 12, 42, 235))
    d.arc([ex - 16, ey + 34, ex + 16, ey + 66], 20, 160, fill=(116, 78, 168, 175), width=4)

    return finish(img, glow_pos=(ex // S, ey // S), glow_rad=26, glow_rgb=(120, 215, 255), glow_a=80)

def draw_executioner(facing, frame):
    """Floating yellow-hooded Executioner in a full-length billowing cloak & sweeping crimson cape (no visible feet!)."""
    img = new_canvas()
    d = ImageDraw.Draw(img)
    bob = int(round(math.sin(frame * math.pi / 2.0) * 12.0))
    sway = int(round(math.cos(frame * math.pi / 2.0) * 16.0))
    wave1 = int(round(math.sin(frame * math.pi / 2.0) * 8.0))
    fx = facing  # -1 left, 0 front, +1 right
    trail = -fx * 28

    # Sweeping dark-crimson full-length cape billowing behind him!
    cape = [
        (114, 148 + bob), (270, 148 + bob),
        (322 + trail + sway, 344 + bob),
        (256 + trail + sway // 2, 368 + bob + wave1),
        (192 + trail, 356 + bob - wave1),
        (128 + trail + sway // 2, 368 + bob + wave1),
        (62 + trail + sway, 344 + bob)
    ]
    d.polygon(cape, fill=(138, 28, 34, 255))
    # Deep crimson cape shadow folds
    d.polygon([(192, 160 + bob), (266, 160 + bob), (316 + trail + sway, 344 + bob), (218 + trail, 360 + bob)], fill=(96, 16, 22, 255))

    # Full-length flowing yellow-gold executioner robe draping all the way to the hem (no feet!)
    robe = [
        (112, 144 + bob), (272, 144 + bob),
        (300 + sway // 2, 348 + bob),
        (246 + sway // 3, 366 + bob - wave1),
        (192, 358 + bob + wave1),
        (138 + sway // 3, 366 + bob - wave1),
        (84 + sway // 2, 348 + bob)
    ]
    d.polygon(robe, fill=(218, 170, 42, 255))
    # Shaded right robe fold & sunlit left highlight
    d.polygon([(192, 148 + bob), (272, 148 + bob), (296 + sway // 2, 348 + bob), (196, 358 + bob + wave1)], fill=(166, 120, 22, 255))
    d.polygon([(118, 150 + bob), (156, 150 + bob), (126 + sway // 3, 360 + bob - wave1), (90 + sway // 2, 346 + bob)], fill=(242, 198, 68, 255))
    # Dark iron-trimmed hem along floating bottom edge
    hem = [
        (86 + sway // 2, 344 + bob), (138 + sway // 3, 362 + bob - wave1),
        (192, 354 + bob + wave1), (246 + sway // 3, 362 + bob - wave1),
        (298 + sway // 2, 344 + bob)
    ]
    d.line(hem, fill=(78, 38, 20, 255), width=10, joint="curve")

    # Leather belt & brass buckle
    d.rectangle([104, 224 + bob, 280, 256 + bob], fill=(88, 44, 22, 255))
    d.rounded_rectangle([174, 218 + bob, 212, 262 + bob], radius=6, fill=(242, 202, 74, 255), outline=(96, 62, 14, 255), width=4)

    # Muscular crimson sleeves / pauldrons
    d.ellipse([78, 154 + bob, 144, 228 + bob], fill=(176, 42, 44, 255))
    d.ellipse([240, 154 + bob, 306, 228 + bob], fill=(176, 42, 44, 255))

    # Yellow executioner hood & glowing amber eyes
    d.polygon([(118, 152 + bob), (266, 152 + bob), (234, 38 + bob), (150, 38 + bob)], fill=(238, 194, 52, 255))
    d.polygon([(192, 38 + bob), (234, 38 + bob), (266, 152 + bob), (200, 152 + bob)], fill=(182, 136, 26, 255))
    ox = fx * 16
    d.ellipse([142 + ox, 78 + bob, 242 + ox, 152 + bob], fill=(18, 14, 24, 255))
    d.ellipse([162 + ox, 104 + bob, 184 + ox, 120 + bob], fill=(255, 190, 45, 255))
    d.ellipse([200 + ox, 104 + bob, 222 + ox, 120 + bob], fill=(255, 190, 45, 255))

    # Gleaming steel broadsword held forward
    sf = 1 if fx >= 0 else -1
    sx, ex = 192 + sf * 48, 192 + sf * 172
    d.polygon([(sx, 208 + bob), (ex, 186 + bob - wave1 // 2), (sx, 226 + bob)], fill=(182, 218, 240, 255))
    d.line([(sx, 212 + bob), (ex, 186 + bob - wave1 // 2)], fill=(255, 255, 255, 255), width=6)
    d.line([(sx - sf * 8, 190 + bob), (sx - sf * 8, 242 + bob)], fill=(238, 192, 54, 255), width=12)
    return finish(img)

def draw_eyeball(frame):
    img = new_canvas()
    d = ImageDraw.Draw(img)
    look = int(round(math.sin(frame * math.pi / 2.0) * 26.0))
    # 3D glossy sclera with subtle pinkish rim
    draw_shaded_sphere(d, 192, 192, 138, (242, 238, 234), (255, 255, 255), (196, 126, 132))
    # Subtle red blood veins around edge
    for ang in (0.3, 1.1, 2.2, 3.0, 3.8, 4.9, 5.7):
        x0, y0 = 192 + math.cos(ang) * 124, 192 + math.sin(ang) * 124
        x1, y1 = 192 + math.cos(ang + 0.12) * 86, 192 + math.sin(ang + 0.12) * 86
        d.line([(x0, y0), (x1, y1)], fill=(210, 56, 64, 165), width=4)
    # Detailed turquoise iris + pupil + wet specular highlight
    icx, icy = 192 + look, 192
    draw_shaded_sphere(d, icx, icy, 64, (42, 186, 224), (150, 245, 255), (16, 86, 128))
    d.ellipse([icx - 30, icy - 30, icx + 30, icy + 30], fill=(14, 16, 28, 255))
    d.ellipse([icx - 24, icy - 28, icx - 4, icy - 8], fill=(255, 255, 255, 235))
    return finish(img)

def draw_boar(frame):
    img = new_canvas()
    d = ImageDraw.Draw(img)
    chomp = (frame % 2) * 14
    # Pointed bristled ears
    d.polygon([(70, 88), (118, 36), (148, 114)], fill=(104, 72, 36, 255))
    d.polygon([(314, 88), (266, 36), (236, 114)], fill=(104, 72, 36, 255))
    # Muscular bristled head
    draw_shaded_sphere(d, 192, 200, 126, (134, 96, 48), (186, 144, 74), (68, 44, 22))
    # Snout
    d.ellipse([118, 178, 266, 274], fill=(222, 146, 166, 255))
    d.ellipse([128, 184, 256, 254], fill=(240, 172, 188, 255))
    d.ellipse([150, 204, 178, 240], fill=(42, 22, 28, 255))
    d.ellipse([206, 204, 234, 240], fill=(42, 22, 28, 255))
    # Curved gleaming ivory tusks
    d.polygon([(82, 278), (128, 232), (118, 314)], fill=(254, 250, 232, 255))
    d.polygon([(302, 278), (256, 232), (266, 314)], fill=(254, 250, 232, 255))
    # Fierce amber eyes
    draw_shaded_sphere(d, 138, 146, 20, (255, 206, 42), (255, 250, 160), (168, 92, 16))
    draw_shaded_sphere(d, 246, 146, 20, (255, 206, 42), (255, 250, 160), (168, 92, 16))
    d.ellipse([132, 140, 146, 154], fill=(20, 12, 16, 255))
    d.ellipse([238, 140, 252, 154], fill=(20, 12, 16, 255))
    d.rounded_rectangle([144, 280+chomp, 240, 314+chomp], radius=10, fill=(32, 12, 18, 255))
    return finish(img)

def draw_apprentice(frame):
    img = new_canvas()
    d = ImageDraw.Draw(img, "RGBA")
    wave = int(round(math.sin(frame * math.pi / 2.0) * 38.0))
    d.polygon([(134, 192), (250, 192), (284, 348), (100, 348)], fill=(156, 56, 48, 255))
    d.polygon([(160, 198), (224, 198), (242, 348), (142, 348)], fill=(58, 166, 86, 255))
    d.line([(134, 214), (62, 160 - wave)], fill=(104, 186, 242, 255), width=30)
    d.line([(250, 214), (322, 160 + wave)], fill=(104, 186, 242, 255), width=30)
    d.ellipse([42, 140 - wave, 84, 182 - wave], fill=(248, 204, 168, 255))
    d.ellipse([300, 140 + wave, 342, 182 + wave], fill=(248, 204, 168, 255))
    d.ellipse([144, 112, 240, 200], fill=(248, 204, 168, 255))
    d.ellipse([166, 144, 182, 160], fill=(24, 20, 34, 255))
    d.ellipse([202, 144, 218, 160], fill=(24, 20, 34, 255))
    d.ellipse([102, 102, 282, 138], fill=(92, 142, 224, 255))
    d.polygon([(136, 112), (248, 112), (192, 22)], fill=(120, 174, 248, 255))
    sh = new_canvas(); sd = ImageDraw.Draw(sh)
    sd.polygon([(192, 22), (248, 112), (192, 112)], fill=(42, 74, 152, 95))
    img = Image.alpha_composite(img, sh)
    return finish(img)

# =============================================================================
# 3. ALL 17 REALISTIC 32-BIT ITEMS + CAULDRON + DOORS + OBSTACLES + FX!
# =============================================================================
def draw_crown(): # 0x28 Jewelled Crown
    img = new_canvas(); d = ImageDraw.Draw(img)
    # Crimson velvet inner cap
    d.ellipse([86, 142, 298, 268], fill=(156, 24, 42, 255))
    # Sculpted gold crown band & 5 fleur peaks
    pts = [(66, 276), (52, 144), (118, 198), (154, 118), (192, 186), (230, 118), (266, 198), (332, 144), (318, 276)]
    d.polygon(pts, fill=(238, 186, 44, 255))
    d.rectangle([64, 244, 320, 292], fill=(214, 158, 32, 255))
    d.line([(68, 250), (316, 250)], fill=(255, 242, 158, 255), width=8)
    d.line([(68, 286), (316, 286)], fill=(142, 92, 16, 255), width=8)
    # Gold finials on peaks
    for px, py in [(52, 138), (154, 112), (230, 112), (332, 138)]:
        draw_shaded_sphere(d, px, py, 14, (245, 202, 64), (255, 250, 190), (156, 102, 18))
    # Faceted jewels (Ruby, Sapphire, Emerald)
    draw_shaded_sphere(d, 192, 268, 18, (235, 34, 52), (255, 190, 190), (118, 10, 22))
    draw_shaded_sphere(d, 124, 268, 15, (42, 132, 245), (190, 232, 255), (16, 52, 138))
    draw_shaded_sphere(d, 260, 268, 15, (44, 206, 108), (195, 255, 215), (16, 98, 46))
    return finish(img, glow_pos=(48, 52), glow_rad=26, glow_rgb=(255, 218, 80), glow_a=70)

def draw_bottle(): # 0x29 Large Bottle (Realistic glass apothecary flask!)
    img = new_canvas(); d = ImageDraw.Draw(img)
    # Cork stopper
    d.polygon([(164, 44), (220, 44), (212, 96), (172, 96)], fill=(184, 134, 78, 255))
    d.polygon([(192, 44), (220, 44), (212, 96), (192, 96)], fill=(138, 94, 48, 255))
    # Glass neck & lip
    d.rounded_rectangle([150, 86, 234, 112], radius=12, fill=(168, 226, 245, 220))
    d.rectangle([166, 106, 218, 162], fill=(154, 218, 240, 195))
    # Round faceted glass body
    draw_shaded_sphere(d, 192, 248, 104, (96, 186, 218), (225, 250, 255), (38, 94, 128))
    # Glowing emerald-aqua magic potion liquid filling lower 65%
    d.chord([102, 158, 282, 338], 10, 170, fill=(42, 224, 182, 240))
    d.ellipse([108, 216, 276, 246], fill=(136, 255, 232, 235)) # glowing meniscus
    # Rising potion bubbles
    for bx, by, br in [(164, 272, 10), (216, 290, 8), (194, 252, 7)]:
        d.ellipse([bx-br, by-br, bx+br, by+br], fill=(215, 255, 248, 220))
    # Crisp curved glass reflection streak
    d.arc([114, 170, 270, 326], 195, 250, fill=(255, 255, 255, 230), width=14)
    return finish(img, glow_pos=(48, 60), glow_rad=26, glow_rgb=(75, 245, 210), glow_a=75)

def draw_key(): # 0x2A Door Key
    img = new_canvas(); d = ImageDraw.Draw(img)
    # Ornate trefoil bow (left)
    d.ellipse([48, 124, 164, 240], fill=(232, 182, 46, 255))
    d.ellipse([76, 152, 136, 212], fill=(0, 0, 0, 0))
    d.arc([54, 130, 158, 234], 180, 340, fill=(255, 244, 162, 255), width=10)
    # Turned shaft
    d.rounded_rectangle([148, 168, 336, 196], radius=10, fill=(224, 172, 40, 255))
    d.line([(152, 174), (330, 174)], fill=(255, 244, 168, 255), width=6)
    d.line([(152, 192), (330, 192)], fill=(138, 90, 18, 255), width=6)
    # Collar rings
    for cx in (168, 186):
        d.rounded_rectangle([cx, 158, cx + 12, 206], radius=4, fill=(248, 208, 72, 255))
    # Key teeth / wards
    d.rectangle([264, 194, 286, 256], fill=(212, 158, 34, 255))
    d.rectangle([302, 194, 326, 268], fill=(212, 158, 34, 255))
    d.rectangle([282, 224, 306, 244], fill=(238, 192, 56, 255))
    return finish(img, glow_pos=(48, 48), glow_rad=24, glow_rgb=(255, 220, 80), glow_a=65)

def draw_fleur_de_lys(): # 0x2B Fleur de Lys
    img = new_canvas(); d = ImageDraw.Draw(img)
    # Center spear petal
    d.polygon([(192, 34), (232, 136), (214, 252), (170, 252), (152, 136)], fill=(242, 194, 48, 255))
    d.polygon([(192, 42), (192, 246), (174, 246), (158, 138)], fill=(255, 238, 140, 255))
    # Sweeping left & right curved petals
    d.pieslice([48, 118, 208, 278], 130, 310, fill=(232, 180, 42, 255))
    d.pieslice([176, 118, 336, 278], 230, 50, fill=(212, 158, 34, 255))
    # Lower fanned tail
    d.polygon([(164, 262), (220, 262), (252, 344), (192, 322), (132, 344)], fill=(224, 172, 38, 255))
    # Horizontal gold collar band
    d.rounded_rectangle([118, 232, 266, 268], radius=12, fill=(250, 212, 74, 255), outline=(132, 84, 16, 255), width=6)
    return finish(img, glow_pos=(48, 48), glow_rad=26, glow_rgb=(255, 224, 90), glow_a=70)

def draw_axe(): # 0x2C Sharp Axe
    img = new_canvas(); d = ImageDraw.Draw(img)
    # Hardwood diagonal haft with leather grip
    d.line([(86, 334), (288, 76)], fill=(124, 74, 38, 255), width=28)
    d.line([(82, 330), (284, 72)], fill=(176, 114, 62, 255), width=10)
    # Leather grip bands
    for t in (0.14, 0.22, 0.30):
        gx, gy = 86 + (288 - 86) * t, 334 + (76 - 334) * t
        d.ellipse([gx - 18, gy - 18, gx + 18, gy + 18], fill=(74, 38, 22, 255))
    # Double-beveled gleaming steel crescent blade
    blade = [(224, 118), (334, 134), (350, 212), (314, 278), (218, 214), (198, 162)]
    d.polygon(blade, fill=(168, 192, 214, 255))
    edge = [(316, 136), (336, 134), (352, 212), (316, 280), (294, 260), (324, 206)]
    d.polygon(edge, fill=(242, 252, 255, 255))
    # Iron socket & top spike
    d.polygon([(264, 62), (308, 44), (296, 98), (254, 108)], fill=(112, 126, 146, 255))
    return finish(img, glow_pos=(64, 48), glow_rad=22, glow_rgb=(190, 232, 255), glow_a=65)

def draw_ball_and_chain(): # 0x2D Ball & Chain (Realistic 3D iron spiked ball + chain links!)
    img = new_canvas(); d = ImageDraw.Draw(img)
    # Forged iron chain links curving from top-right shackle to bottom-left heavy ball
    link_pts = [(286, 92), (262, 126), (242, 162), (222, 198), (196, 224)]
    for i, (lx, ly) in enumerate(link_pts):
        w, h = (26, 16) if (i % 2 == 0) else (16, 26)
        d.ellipse([lx - w, ly - h, lx + w, ly + h], outline=(118, 130, 150, 255), width=10)
        d.arc([lx - w, ly - h, lx + w, ly + h], 190, 320, fill=(214, 228, 245, 255), width=4)
    # Wrist shackle cuff (top-right)
    d.ellipse([266, 44, 342, 114], outline=(128, 138, 156, 255), width=14)
    d.arc([266, 44, 342, 114], 180, 340, fill=(224, 236, 250, 255), width=6)
    # Heavy 3D cast-iron spiked ball (bottom-left)
    bx, by, br = 148, 256, 86
    # Steel spikes around perimeter
    for ang in (0.4, 1.3, 2.2, 3.1, 4.0, 4.9, 5.8):
        sx, sy = bx + math.cos(ang) * (br + 24), by + math.sin(ang) * (br + 24)
        p1 = (bx + math.cos(ang - 0.24) * (br - 8), by + math.sin(ang - 0.24) * (br - 8))
        p2 = (bx + math.cos(ang + 0.24) * (br - 8), by + math.sin(ang + 0.24) * (br - 8))
        d.polygon([p1, (sx, sy), p2], fill=(168, 182, 204, 255))
        d.line([p1, (sx, sy)], fill=(238, 246, 255, 255), width=4)
    draw_shaded_sphere(d, bx, by, br, (82, 90, 108), (196, 212, 232), (28, 32, 42))
    # Front-facing spike stud
    draw_shaded_sphere(d, bx + 18, by + 16, 16, (144, 158, 180), (242, 248, 255), (46, 52, 66))
    return finish(img)

def draw_door(side_left, open_step): # 0x2E..0x31 (left), 0x32..0x35 (right); open_step 0=open, 3=closed
    img = new_canvas(); d = ImageDraw.Draw(img)
    # Classic medieval arched stone doorway (straight vertical jambs rising to a true stone arch + keystone!)
    # Outer stone frame: straight bottom half + curved arch top (radius 172 at y=184 -> top at y=12)
    d.pieslice([20, 12, 364, 356], 180, 360, fill=(78, 82, 98, 255), outline=(26, 28, 38, 255), width=8)
    d.rectangle([20, 184, 364, 376], fill=(78, 82, 98, 255), outline=(26, 28, 38, 255), width=8)
    d.rectangle([28, 176, 356, 196], fill=(78, 82, 98, 255)) # seamless join between arch & jambs
    # Carved stone voussoir joints around the arch & jambs + raised keystone at top center
    for ang in (205, 232, 258, 282, 308, 335):
        rad = math.radians(ang)
        d.line([(192 + math.cos(rad) * 140, 184 + math.sin(rad) * 140),
                (192 + math.cos(rad) * 170, 184 + math.sin(rad) * 170)], fill=(40, 42, 54, 255), width=5)
    for sy in (236, 304):
        d.line([(24, sy), (52, sy)], fill=(40, 42, 54, 255), width=5)
        d.line([(332, sy), (360, sy)], fill=(40, 42, 54, 255), width=5)
    # Highlighted top keystone
    d.polygon([(170, 10), (214, 10), (206, 48), (178, 48)], fill=(122, 128, 148, 255), outline=(32, 34, 46, 255))
    d.line([(174, 14), (210, 14)], fill=(176, 184, 206, 255), width=5)

    # Dark shadowed arched interior doorway mask
    arch_mask = Image.new("L", (SZ, SZ), 0)
    md = ImageDraw.Draw(arch_mask)
    md.pieslice([52, 46, 332, 326], 180, 360, fill=255)
    md.rectangle([52, 184, 332, 374], fill=255)
    d.pieslice([52, 46, 332, 326], 180, 360, fill=(14, 10, 22, 255))
    d.rectangle([52, 184, 332, 374], fill=(14, 10, 22, 255))

    # Paint the oak door leaf onto a temp layer and clip cleanly to the exact medieval arch opening!
    leaf = new_canvas(); ld = ImageDraw.Draw(leaf)
    frac = [0.16, 0.44, 0.72, 1.0][open_step]
    leaf_w = int(280 * frac)
    x0 = 52 if side_left else (332 - leaf_w)
    x1 = x0 + leaf_w
    ld.rectangle([x0, 46, x1, 374], fill=(118, 70, 36, 255))
    # Vertical oak planks & wood-grain highlight bevels
    if leaf_w > 48:
        for px in range(x0 + 46, x1 - 12, 46):
            ld.line([(px, 46), (px, 374)], fill=(58, 30, 14, 255), width=6)
            ld.line([(px + 6, 46), (px + 6, 374)], fill=(158, 98, 54, 195), width=4)
    # Forged-iron horizontal hinge straps with rivets
    for hy in (144, 286):
        ld.rectangle([x0, hy, x1, hy + 24], fill=(64, 70, 86, 255), outline=(24, 26, 36, 255), width=3)
        ld.line([(x0 + 4, hy + 4), (x1 - 4, hy + 4)], fill=(166, 182, 208, 255), width=4)
        if leaf_w > 70:
            for rx in range(x0 + 26, x1 - 18, 56):
                ld.ellipse([rx - 5, hy + 7, rx + 5, hy + 17], fill=(208, 220, 240, 255))
    # Ornate brass drop-ring handle & backplate
    if leaf_w > 60:
        hx = (x1 - 38) if side_left else (x0 + 38)
        ld.rectangle([hx - 14, 194, hx + 14, 236], fill=(168, 126, 32, 255), outline=(68, 42, 12, 255), width=3)
        ld.ellipse([hx - 18, 210, hx + 18, 246], outline=(244, 202, 68, 255), width=10)
    # Clip oak door leaf to the exact medieval arch silhouette!
    img.paste(leaf, (0, 0), arch_mask)
    return finish(img, outline=False)

def draw_cauldron(frame=0): # 0x36 Magic Cauldron (4-frame animated bubbling cast-iron cauldron!)
    img = new_canvas(); d = ImageDraw.Draw(img)
    # Three cast-iron claw feet
    d.polygon([(104, 304), (138, 304), (112, 368), (82, 362)], fill=(42, 46, 58, 255))
    d.polygon([(246, 304), (280, 304), (302, 362), (272, 368)], fill=(42, 46, 58, 255))
    d.polygon([(176, 316), (208, 316), (202, 372), (182, 372)], fill=(32, 34, 44, 255))
    # Iron side carrying rings
    d.ellipse([36, 178, 92, 236], outline=(84, 92, 110, 255), width=12)
    d.ellipse([292, 178, 348, 236], outline=(84, 92, 110, 255), width=12)
    # Heavy 3D rounded cast-iron belly
    draw_shaded_sphere(d, 192, 232, 128, (58, 64, 78), (146, 160, 184), (22, 24, 34))
    # Thick rolled cast-iron rim
    d.ellipse([66, 116, 318, 178], fill=(82, 90, 108, 255), outline=(26, 28, 38, 255), width=6)
    d.arc([70, 118, 314, 174], 180, 360, fill=(182, 196, 218, 255), width=8)
    # Rippling glowing turquoise-emerald bubbling magic potion inside!
    pulse = int(round(math.sin(frame * math.pi / 2.0) * 6.0))
    d.ellipse([86, 128, 298, 168], fill=(34, 206, 184, 255))
    d.ellipse([108 - pulse, 134, 276 + pulse, 162], fill=(116, 255, 232, 255))
    # Surface boiling blisters that swell and pop across the 4 frames
    blisters = [
        [(134, 142, 20), (206, 146, 14), (254, 138, 12)],
        [(134, 132, 24), (206, 140, 20), (170, 148, 14)],
        [(170, 138, 22), (242, 144, 18), (122, 146, 12)],
        [(170, 126, 16), (242, 134, 22), (192, 148, 18)],
    ][frame % 4]
    for bx, by, br in blisters:
        draw_shaded_sphere(d, bx, by, br, (74, 238, 218), (242, 255, 255), (24, 136, 142))
    # Rising luminous floating bubbles above the rim (continuous 4-frame cycle!)
    rising = [
        [(148, 108, 16), (224, 82, 13), (186, 48, 10), (252, 118, 11)],
        [(144, 88, 15),  (228, 60, 11), (190, 28, 7),  (248, 98, 13)],
        [(140, 68, 13),  (230, 38, 8),  (164, 116, 14),(244, 78, 12)],
        [(138, 46, 9),   (198, 112, 16),(160, 96, 15), (240, 56, 9)],
    ][frame % 4]
    for bx, by, br in rising:
        draw_shaded_sphere(d, bx, by, br, (92, 246, 230), (245, 255, 255), (32, 148, 156))
    return finish(img, glow_pos=(48, 34), glow_rad=32 + (frame % 2) * 3, glow_rgb=(70, 245, 220), glow_a=88 + (frame % 2) * 14)

def draw_shooting_star(): # 0x37 Shooting Star (Crisp, symmetrical, faceted golden star!)
    img = new_canvas(); d = ImageDraw.Draw(img)
    # Trailing golden comet rays behind star
    for dy, w, al in [(-24, 12, 115), (0, 18, 155), (24, 12, 115)]:
        d.line([(28, 296 + dy), (186, 192 + dy // 2)], fill=(255, 224, 96, al), width=w)
    # Outer golden 5-pointed star with 3D beveled facets (perfect symmetry!)
    cx, cy = 206, 184
    r_out, r_in = 134, 54
    pts_out = [(cx + math.cos(-math.pi/2 + i * 2*math.pi/5) * r_out,
                cy + math.sin(-math.pi/2 + i * 2*math.pi/5) * r_out) for i in range(5)]
    pts_in  = [(cx + math.cos(-math.pi/2 + (i + 0.5) * 2*math.pi/5) * r_in,
                cy + math.sin(-math.pi/2 + (i + 0.5) * 2*math.pi/5) * r_in) for i in range(5)]
    # Draw alternating lit & shaded 3D crystal facets for each point!
    for i in range(5):
        p_out = pts_out[i]
        p_in_l = pts_in[(i - 1) % 5]
        p_in_r = pts_in[i]
        d.polygon([(cx, cy), p_in_l, p_out], fill=(255, 242, 138, 255)) # bright sunlit facet
        d.polygon([(cx, cy), p_out, p_in_r], fill=(224, 162, 34, 255))  # rich gold shaded facet
    # Bright white-gold core glint
    draw_star_poly(d, cx, cy, 48, 16, 5, -math.pi/2, (255, 255, 232, 255))
    return finish(img, glow_pos=(52, 46), glow_rad=32, glow_rgb=(255, 232, 95), glow_a=95)

def draw_scroll(): # 0x38 Scroll
    img = new_canvas(); d = ImageDraw.Draw(img)
    # Turned wooden end rollers
    d.rounded_rectangle([54, 72, 330, 112], radius=16, fill=(142, 86, 44, 255))
    d.rounded_rectangle([54, 272, 330, 312], radius=16, fill=(142, 86, 44, 255))
    for rx in (54, 306):
        d.ellipse([rx, 68, rx + 26, 116], fill=(216, 168, 56, 255))
        d.ellipse([rx, 268, rx + 26, 316], fill=(216, 168, 56, 255))
    # Aged parchment sheet
    d.rectangle([82, 100, 302, 284], fill=(238, 220, 174, 255))
    d.rectangle([82, 100, 302, 122], fill=(198, 174, 128, 255))
    d.rectangle([82, 262, 302, 284], fill=(198, 174, 128, 255))
    # Arcane calligraphy lines
    for ly in (142, 170, 198, 226):
        d.line([(114, ly), (268, ly)], fill=(96, 62, 38, 210), width=7)
    # Crimson wax seal
    draw_shaded_sphere(d, 252, 246, 26, (198, 36, 42), (248, 118, 112), (104, 14, 18))
    return finish(img)

def draw_chalice(): # 0x39 Golden Chalice
    img = new_canvas(); d = ImageDraw.Draw(img)
    # Wide ornate base & sculpted stem
    d.ellipse([106, 302, 278, 354], fill=(212, 156, 32, 255))
    d.ellipse([116, 306, 268, 342], fill=(246, 206, 72, 255))
    d.rectangle([172, 206, 212, 316], fill=(224, 172, 40, 255))
    draw_shaded_sphere(d, 192, 258, 28, (238, 188, 52), (255, 244, 162), (146, 94, 18))
    # Gleaming gold cup bowl
    d.pieslice([82, 46, 302, 238], 0, 180, fill=(234, 182, 44, 255))
    d.pieslice([104, 62, 252, 224], 15, 165, fill=(255, 234, 122, 215))
    d.ellipse([82, 108, 302, 156], fill=(252, 218, 86, 255), outline=(146, 94, 18, 255), width=6)
    d.ellipse([98, 116, 286, 148], fill=(162, 108, 24, 255))
    # Ruby jewel on cup
    draw_shaded_sphere(d, 192, 186, 18, (228, 34, 48), (255, 185, 185), (112, 12, 20))
    return finish(img, glow_pos=(48, 46), glow_rad=26, glow_rgb=(255, 224, 90), glow_a=75)

def draw_lyre(): # 0x3A Little Lyre
    img = new_canvas(); d = ImageDraw.Draw(img)
    # Rosewood soundbox base
    d.rounded_rectangle([116, 266, 268, 344], radius=32, fill=(146, 76, 38, 255), outline=(74, 36, 16, 255), width=6)
    # Curved golden horns
    d.arc([62, 62, 206, 300], 95, 285, fill=(238, 190, 52, 255), width=24)
    d.arc([178, 62, 322, 300], 255, 85, fill=(214, 162, 36, 255), width=24)
    # Top crossbar
    d.rounded_rectangle([94, 72, 290, 104], radius=12, fill=(246, 204, 68, 255))
    # Delicate silver strings
    for sx in (152, 172, 192, 212, 232):
        d.line([(sx, 96), (sx, 272)], fill=(232, 244, 255, 240), width=5)
    return finish(img, glow_pos=(48, 48), glow_rad=24, glow_rgb=(255, 220, 105), glow_a=65)

def draw_coat_of_arms(): # 0x3B Coat of Arms
    img = new_canvas(); d = ImageDraw.Draw(img)
    shield = [(74, 52), (310, 52), (304, 206), (252, 304), (192, 352), (132, 304), (80, 206)]
    d.polygon(shield, fill=(182, 194, 212, 255)) # Steel rim
    # Quartered crimson & royal blue heraldry
    d.polygon([(92, 70), (192, 70), (192, 192), (96, 192)], fill=(196, 36, 44, 255))
    d.polygon([(192, 70), (292, 70), (288, 192), (192, 192)], fill=(38, 82, 186, 255))
    d.polygon([(96, 192), (192, 192), (192, 330), (144, 290)], fill=(38, 82, 186, 255))
    d.polygon([(192, 192), (288, 192), (240, 290), (192, 330)], fill=(196, 36, 44, 255))
    # Golden cross & center emblem
    d.rectangle([180, 70, 204, 332], fill=(246, 202, 58, 255))
    d.rectangle([94, 180, 290, 204], fill=(246, 202, 58, 255))
    draw_star_poly(d, 192, 192, 42, 18, 4, 0, (255, 244, 156, 255))
    return finish(img, glow_pos=(48, 48), glow_rad=24, glow_rgb=(255, 215, 90), glow_a=60)

def draw_goblet(): # 0x40 Goblet of Wine
    img = new_canvas(); d = ImageDraw.Draw(img)
    # Silver/pewter stem & base
    d.ellipse([122, 314, 262, 354], fill=(168, 182, 202, 255))
    d.rectangle([178, 216, 206, 324], fill=(186, 200, 220, 255))
    # Crystal-silver goblet cup filled with rich ruby wine
    d.pieslice([104, 52, 280, 236], 0, 180, fill=(194, 208, 228, 255))
    d.pieslice([118, 76, 266, 224], 0, 180, fill=(164, 20, 44, 255))
    d.ellipse([104, 114, 280, 154], fill=(214, 226, 244, 255))
    d.ellipse([116, 120, 268, 148], fill=(212, 32, 62, 255))
    # Specular glass highlight
    d.arc([120, 126, 250, 220], 110, 165, fill=(255, 240, 245, 225), width=10)
    return finish(img, glow_pos=(48, 44), glow_rad=22, glow_rgb=(255, 90, 120), glow_a=65)

def draw_sword(): # 0x41 Strong Sword
    img = new_canvas(); d = ImageDraw.Draw(img)
    # Diagonal gleaming broadsword from bottom-left hilt to top-right tip
    # Blade (two-tone bevel along central fuller!)
    d.polygon([(128, 256), (316, 52), (336, 48), (332, 68), (146, 274)], fill=(182, 212, 236, 255))
    d.polygon([(128, 256), (316, 52), (336, 48), (138, 265)], fill=(244, 252, 255, 255))
    # Ornate gold crossguard
    d.line([(88, 216), (186, 314)], fill=(238, 192, 48, 255), width=26)
    d.line([(90, 212), (184, 306)], fill=(255, 242, 152, 255), width=8)
    # Leather-wrapped grip
    d.line([(126, 274), (66, 334)], fill=(96, 48, 28, 255), width=24)
    # Ruby pommel
    draw_shaded_sphere(d, 58, 340, 22, (226, 36, 52), (255, 195, 195), (112, 12, 22))
    return finish(img, glow_pos=(58, 38), glow_rad=24, glow_rgb=(175, 232, 255), glow_a=75)

def draw_trapdoor(): # 0x42 Locked Trapdoor
    img = new_canvas(); d = ImageDraw.Draw(img)
    d.rounded_rectangle([12, 260, 372, 372], radius=14, fill=(116, 68, 36, 255), outline=(28, 16, 10, 255), width=8)
    d.line([(20, 272), (364, 272)], fill=(178, 114, 64, 255), width=10)
    for sx in (54, 174, 294):
        d.rectangle([sx, 260, sx + 34, 372], fill=(74, 82, 100, 255), outline=(22, 24, 34, 255), width=4)
        d.line([(sx + 8, 264), (sx + 8, 368)], fill=(178, 196, 224, 255), width=6)
    d.rounded_rectangle([154, 280, 230, 352], radius=14, fill=(236, 184, 44, 255), outline=(64, 36, 10, 255), width=6)
    d.ellipse([180, 300, 204, 324], fill=(28, 16, 8, 255))
    return finish(img, outline=False)

def draw_barrier(): # 0x43 Locked Barrier
    img = new_canvas(); d = ImageDraw.Draw(img)
    for bx in (138, 180, 222):
        d.rectangle([bx, 0, bx + 26, SZ], fill=(70, 78, 96, 255), outline=(18, 20, 30, 255), width=4)
        d.line([(bx + 8, 0), (bx + 8, SZ)], fill=(182, 202, 232, 255), width=6)
    for by in (48, 174, 300):
        d.rounded_rectangle([118, by, 266, by + 36], radius=8, fill=(84, 92, 112, 255), outline=(18, 20, 30, 255), width=4)
        d.line([(124, by + 8), (260, by + 8)], fill=(196, 212, 238, 255), width=6)
    d.rounded_rectangle([154, 154, 230, 230], radius=14, fill=(238, 186, 44, 255), outline=(64, 36, 10, 255), width=6)
    d.ellipse([180, 174, 204, 198], fill=(28, 16, 8, 255))
    d.rectangle([188, 192, 196, 216], fill=(28, 16, 8, 255))
    return finish(img, outline=False)

def draw_spell_book(): # 0x44 Spell Book
    img = new_canvas(); d = ImageDraw.Draw(img)
    # Thick leather-bound grimoire
    d.rounded_rectangle([72, 60, 312, 336], radius=18, fill=(108, 36, 134, 255), outline=(42, 14, 58, 255), width=8)
    # Spine
    d.rounded_rectangle([72, 60, 116, 336], radius=14, fill=(76, 22, 98, 255))
    # Gilded page edges
    d.rectangle([286, 78, 306, 318], fill=(244, 232, 184, 255))
    # Gold corner clasps
    for cx, cy in [(274, 62), (274, 298)]:
        d.rectangle([cx, cy, 312, cy + 38], fill=(238, 190, 48, 255))
    # Glowing arcane star sigil on cover
    draw_star_poly(d, 202, 198, 66, 24, 6, 0, (255, 228, 92, 255))
    draw_shaded_sphere(d, 202, 198, 18, (96, 238, 255), (242, 255, 255), (28, 128, 168))
    return finish(img, glow_pos=(50, 50), glow_rad=26, glow_rgb=(170, 120, 255), glow_a=75)

def draw_wand(): # 0x45 Magic Wand
    img = new_canvas(); d = ImageDraw.Draw(img)
    d.line([(62, 326), (294, 94)], fill=(104, 60, 32, 255), width=22)
    d.line([(58, 322), (290, 90)], fill=(168, 108, 56, 255), width=8)
    # Gold spiral rings along shaft
    for t in (0.25, 0.45, 0.65):
        wx, wy = 62 + 232 * t, 326 - 232 * t
        d.ellipse([wx - 14, wy - 14, wx + 14, wy + 14], fill=(242, 198, 56, 255))
    # Radiant glowing crystal star tip!
    draw_star_poly(d, 302, 86, 62, 20, 6, 0.3, (128, 244, 255, 255))
    draw_star_poly(d, 302, 86, 34, 12, 6, 0.3, (255, 255, 255, 255))
    return finish(img, glow_pos=(75, 22), glow_rad=26, glow_rgb=(110, 240, 255), glow_a=100)

def draw_sack_of_spells(): # 0x46 Sack of Spells
    img = new_canvas(); d = ImageDraw.Draw(img)
    # Cinched velvety purple-brown magic pouch
    d.polygon([(148, 86), (236, 86), (218, 148), (166, 148)], fill=(142, 74, 178, 255))
    draw_shaded_sphere(d, 192, 244, 108, (132, 68, 168), (198, 124, 232), (62, 28, 86))
    # Golden drawstring cord & bow
    d.rounded_rectangle([144, 134, 240, 158], radius=10, fill=(246, 202, 58, 255))
    # Glowing arcane runes & sparkles
    draw_star_poly(d, 192, 244, 42, 14, 5, -math.pi/2, (255, 236, 112, 255))
    for sx, sy in [(136, 74), (248, 66), (192, 48)]:
        draw_star_poly(d, sx, sy, 18, 6, 4, 0, (160, 248, 255, 240))
    return finish(img, glow_pos=(48, 48), glow_rad=28, glow_rgb=(185, 135, 255), glow_a=80)

def draw_sorcerers_moon(): # 0x47 Sorcerer's Moon
    img = new_canvas(); d = ImageDraw.Draw(img)
    # Luminous sculpted silver-gold crescent moon
    moon = new_canvas(); md = ImageDraw.Draw(moon)
    draw_shaded_sphere(md, 192, 192, 134, (238, 228, 178), (255, 254, 235), (156, 146, 108))
    # Carve crisp crescent cutout
    md.ellipse([136, 56, 368, 296], fill=(0, 0, 0, 0))
    img = Image.alpha_composite(img, moon)
    # Companion tiny star inside crescent
    d = ImageDraw.Draw(img)
    draw_star_poly(d, 254, 166, 34, 11, 4, 0, (255, 248, 175, 255))
    return finish(img, glow_pos=(46, 48), glow_rad=30, glow_rgb=(215, 235, 255), glow_a=85)

def draw_splash(frame): # 0x48..0x4B River Water Splash
    img = new_canvas(); d = ImageDraw.Draw(img)
    for i in range(9):
        ang = -math.pi + (i + 0.5) * (math.pi / 9.0)
        dist = 78 + (i % 3) * 34 + frame * 10
        dx, dy = 192 + math.cos(ang) * dist, 298 + math.sin(ang) * dist
        r = 22 - (i % 3) * 4
        draw_shaded_sphere(d, dx, dy, r, (78, 204, 242), (240, 254, 255), (28, 114, 168))
    d.ellipse([66, 268, 318, 348], fill=(128, 228, 255, 225))
    d.ellipse([98, 282, 286, 336], fill=(238, 252, 255, 240))
    return finish(img, outline=False)

def draw_explosion(frame): # 0x4C..0x4F Enemy Fireball Explosion
    img = new_canvas(); d = ImageDraw.Draw(img)
    r = [164, 142, 102, 58][frame]
    cols = [(245, 62, 18, 235), (255, 152, 28, 245), (255, 246, 148, 255)]
    for ci, frac in enumerate([1.0, 0.72, 0.42]):
        rr = max(16, int(r * frac))
        draw_star_poly(d, 192, 192, rr, int(rr * 0.56), 8, frame * 0.35 + ci * 0.2, cols[ci])
    return finish(img, glow_pos=(48, 48), glow_rad=40, glow_rgb=(255, 140, 30), glow_a=110, outline=False)

def draw_rescue_star(frame): # 0x50..0x53 Crisp Symmetrical Spinning Rescue Star!
    img = new_canvas(); d = ImageDraw.Draw(img)
    ang0 = frame * (math.pi / 8.0)
    # Outer 8-point golden star with alternating long/medium crystal rays
    pts = []
    for i in range(16):
        ang = ang0 + i * (math.pi / 8.0)
        if i % 2 == 0:
            rad = 152 if (i % 4 == 0) else 112
        else:
            rad = 38
        pts.append((192 + math.cos(ang) * rad, 192 + math.sin(ang) * rad))
    d.polygon(pts, fill=(255, 218, 64, 255))
    # Bright inner 8-point white-gold star
    draw_star_poly(d, 192, 192, 104, 24, 8, ang0, (255, 254, 224, 255))
    draw_shaded_sphere(d, 192, 192, 28, (255, 255, 245), (255, 255, 255), (255, 224, 110))
    return finish(img, glow_pos=(48, 48), glow_rad=42, glow_rgb=(255, 236, 105), glow_a=125, outline=False)

# =============================================================================
# Generate ALL 96 Sprites (0x00..0x5F) — 100% Natively Painted!
# =============================================================================
ITEMS = {
    0x28: draw_crown,
    0x29: draw_bottle,
    0x2A: draw_key,
    0x2B: draw_fleur_de_lys,
    0x2C: draw_axe,
    0x2D: draw_ball_and_chain,
    0x36: draw_cauldron,
    0x37: draw_shooting_star,
    0x38: draw_scroll,
    0x39: draw_chalice,
    0x3A: draw_lyre,
    0x3B: draw_coat_of_arms,
    0x40: draw_goblet,
    0x41: draw_sword,
    0x42: draw_trapdoor,
    0x43: draw_barrier,
    0x44: draw_spell_book,
    0x45: draw_wand,
    0x46: draw_sack_of_spells,
    0x47: draw_sorcerers_moon,
}

for sid in range(96):
    if 0x00 <= sid <= 0x03:   im = draw_mask(sid - 0x00)
    elif 0x04 <= sid <= 0x07: im = draw_ghost(-1, sid - 0x04)
    elif 0x08 <= sid <= 0x0B: im = draw_ghost(0, sid - 0x08)
    elif 0x0C <= sid <= 0x0F: im = draw_ghost(1, sid - 0x0C)
    elif 0x10 <= sid <= 0x13: im = draw_executioner(-1, sid - 0x10)
    elif 0x14 <= sid <= 0x17: im = draw_executioner(0, sid - 0x14)
    elif 0x18 <= sid <= 0x1B: im = draw_executioner(1, sid - 0x18)
    elif 0x1C <= sid <= 0x1F: im = draw_sorcerer(-1, sid - 0x1C)
    elif 0x20 <= sid <= 0x23: im = draw_sorcerer(0, sid - 0x20)
    elif 0x24 <= sid <= 0x27: im = draw_sorcerer(1, sid - 0x24)
    elif 0x2E <= sid <= 0x31: im = draw_door(True, sid - 0x2E)
    elif 0x32 <= sid <= 0x35: im = draw_door(False, sid - 0x32)
    elif 0x3C <= sid <= 0x3F: im = draw_eyeball(sid - 0x3C)
    elif 0x48 <= sid <= 0x4B: im = draw_splash(sid - 0x48)
    elif 0x4C <= sid <= 0x4F: im = draw_explosion(sid - 0x4C)
    elif 0x50 <= sid <= 0x53: im = draw_rescue_star(sid - 0x50)
    elif 0x54 <= sid <= 0x57: im = draw_apprentice(sid - 0x54)
    elif 0x58 <= sid <= 0x5B: im = draw_boar(sid - 0x58)
    elif sid in ITEMS:        im = ITEMS[sid]()
    else:                     im = draw_rescue_star(sid % 4)
    im.save(os.path.join(OUT_SPR, f"spr_{sid:02X}.png"))

OUT_ANIM = "/home/dave/cpp_projects/SorceryUltra/assets/anim"
os.makedirs(OUT_ANIM, exist_ok=True)
for fi in range(4):
    draw_cauldron(fi).save(os.path.join(OUT_ANIM, f"cauldron_{fi}.png"))

print("Successfully generated ALL 96 realistic 4x-supersampled 96x96 sprites + 4 bubbling cauldron frames!")
