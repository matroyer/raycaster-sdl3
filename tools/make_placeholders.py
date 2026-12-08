#!/usr/bin/env python3
"""Generates the placeholder images of the status bar and the pickups.

Run from the repository root: python3 tools/make_placeholders.py
Needs Pillow. The images are drawn at 4x and shrunk, for smooth edges.
Replace them with real art whenever it exists: only the sizes matter (see
hds/raycaster.h for the HUD_* layout, which the status bar is drawn for).
"""

import math

from PIL import Image, ImageDraw, ImageFont

SS = 4  # supersampling factor
WIN_X = 1280
HUD_H = 100
DIGIT_W, DIGIT_H = 24, 32
KEY_SIZE = 32
WEAPON_SIZE = 256
WEAPON_FRAMES = 4

GOLD = (236, 190, 52)
SILVER = (196, 204, 214)


def font(size):
    for name in ("DejaVuSans-Bold.ttf", "LiberationSans-Bold.ttf"):
        try:
            return ImageFont.truetype(name, size)
        except OSError:
            pass
    return ImageFont.load_default(size)


def canvas(w, h, color=(0, 0, 0, 0)):
    return Image.new("RGBA", (w * SS, h * SS), color)


def shrink(img, w, h):
    return img.resize((w, h), Image.LANCZOS)


def box(d, x0, y0, x1, y1, fill, outline=None, width=1, radius=0):
    d.rounded_rectangle([x0 * SS, y0 * SS, x1 * SS, y1 * SS], radius * SS,
                        fill=fill, outline=outline, width=int(width * SS))


def ellipse(d, x0, y0, x1, y1, fill, outline=None, width=1):
    d.ellipse([x0 * SS, y0 * SS, x1 * SS, y1 * SS], fill=fill,
              outline=outline, width=int(width * SS))


def shade(color, k):
    return tuple(max(0, min(255, int(c * k))) for c in color[:3]) + (255,)


def shadow(d, cx, y, w):
    ellipse(d, cx - w / 2, y - 5, cx + w / 2, y + 5, (0, 0, 0, 90))


# Pickup sprites: TEX_W x TEX_H, transparent, the object standing on the
# floor. A sprite is one cell wide, so they are drawn at ITEM_SCALE of their
# size, anchored at the bottom, to look like things one picks up.
ITEM_SCALE = 0.65


def item(img):
    full = shrink(img, 256, 256)
    side = int(256 * ITEM_SCALE)
    out = Image.new("RGBA", (256, 256), (0, 0, 0, 0))
    out.alpha_composite(full.resize((side, side), Image.LANCZOS),
                        ((256 - side) // 2, 252 - side))
    return out

def medkit():
    img = canvas(256, 256)
    d = ImageDraw.Draw(img)
    shadow(d, 128, 246, 150)
    box(d, 70, 168, 186, 240, (236, 236, 232, 255), (90, 90, 90, 255), 3, 8)
    box(d, 70, 168, 186, 184, (210, 210, 206, 255), None, 1, 8)
    box(d, 116, 188, 140, 228, (200, 30, 30, 255))
    box(d, 100, 200, 156, 216, (200, 30, 30, 255))
    box(d, 112, 156, 144, 170, (120, 120, 120, 255), None, 1, 4)
    return item(img)


def ammo():
    img = canvas(256, 256)
    d = ImageDraw.Draw(img)
    shadow(d, 128, 246, 150)
    box(d, 72, 190, 184, 242, (70, 76, 62, 255), (30, 34, 28, 255), 3, 5)
    box(d, 72, 206, 184, 218, (214, 170, 40, 255))
    for i in range(4):
        x = 88 + i * 24
        box(d, x, 150, x + 16, 194, (196, 150, 50, 255), (110, 80, 20, 255), 2, 3)
        box(d, x + 2, 140, x + 14, 156, (120, 120, 126, 255), None, 1, 5)
    return item(img)


def key_shape(d, color, cx, top):
    dark = shade(color, 0.55)
    ellipse(d, cx - 30, top, cx + 30, top + 60, color, dark, 3)
    ellipse(d, cx - 13, top + 17, cx + 13, top + 43, (0, 0, 0, 0), dark, 3)
    box(d, cx - 8, top + 56, cx + 8, top + 136, color, dark, 3, 3)
    for y, w in ((top + 98, 30), (top + 118, 22)):
        box(d, cx + 4, y, cx + w, y + 12, color, dark, 3, 2)


def key(color):
    img = canvas(256, 256)
    d = ImageDraw.Draw(img)
    shadow(d, 128, 246, 90)
    key_shape(d, color, 128, 96)
    # a glint along the shaft
    box(d, 122, 160, 126, 220, (255, 255, 255, 120))
    return item(img)


def treasure():
    img = canvas(256, 256)
    d = ImageDraw.Draw(img)
    shadow(d, 128, 246, 130)
    dark = shade(GOLD, 0.55)
    box(d, 92, 228, 164, 242, GOLD, dark, 3, 4)
    box(d, 120, 192, 136, 230, GOLD, dark, 3, 3)
    d.polygon([(x * SS, y * SS) for x, y in
               ((84, 126), (172, 126), (160, 176), (146, 192), (110, 192), (96, 176))],
              fill=GOLD, outline=dark, width=3 * SS)
    box(d, 80, 120, 176, 134, GOLD, dark, 3, 5)
    ellipse(d, 112, 148, 128, 164, (200, 40, 60, 255), (110, 20, 30, 255), 2)
    box(d, 100, 134, 108, 170, (255, 255, 255, 110))
    return item(img)


# Locked doors: the door's wood with the bands and lock in a metal color

def lock_door(color):
    img = Image.open("assets/textures/door.png").convert("RGBA")
    px = img.load()
    for y in list(range(54, 74)) + list(range(182, 202)):
        for x in range(256):
            r, g, b, _ = px[x, y]
            lum = (r + g + b) / 3
            if lum < 120:  # the dark iron band, not the wood
                k = 0.55 + lum / 160
                px[x, y] = tuple(min(255, int(c * k)) for c in color) + (255,)
    big = img.resize((256 * SS, 256 * SS), Image.NEAREST)
    d = ImageDraw.Draw(big)
    dark = shade(color, 0.45)
    box(d, 164, 96, 220, 160, color, dark, 3, 8)
    ellipse(d, 184, 110, 200, 126, (20, 16, 12, 255))
    box(d, 188, 122, 196, 144, (20, 16, 12, 255))
    return shrink(big, 256, 256)


# Status bar, digits and keys

def status_bar():
    img = canvas(WIN_X, HUD_H, (52, 54, 58, 255))
    d = ImageDraw.Draw(img)
    for y in range(HUD_H):  # a vertical gradient, lighter on top
        k = 1.25 - 0.5 * y / HUD_H
        d.rectangle([0, y * SS, WIN_X * SS, (y + 1) * SS],
                    fill=shade((52, 54, 58), k))
    d.rectangle([0, 0, WIN_X * SS, 3 * SS], fill=(150, 152, 158, 255))
    d.rectangle([0, 3 * SS, WIN_X * SS, 5 * SS], fill=(20, 20, 22, 255))
    label = font(14 * SS)
    fields = (("SCORE", 140, 380), ("LIVES", 420, 540), ("HEALTH", 580, 740),
              ("AMMO", 780, 940), ("KEYS", 980, 1140))
    for name, x0, x1 in fields:
        box(d, x0, 12, x1, 90, (16, 18, 26, 255), (120, 124, 132, 255), 2, 6)
        d.text((((x0 + x1) / 2) * SS, 24 * SS), name, font=label,
               fill=(190, 194, 204, 255), anchor="mm")
    for cx in (1030, 1090):  # the two key slots
        box(d, cx - 21, 46, cx + 21, 86, (30, 34, 44, 255), (70, 74, 84, 255), 2, 4)
    return shrink(img, WIN_X, HUD_H)


def digits():
    img = canvas(10 * DIGIT_W, DIGIT_H)
    d = ImageDraw.Draw(img)
    f = font(28 * SS)
    for i in range(10):
        cx = (i * DIGIT_W + DIGIT_W / 2) * SS
        cy = DIGIT_H / 2 * SS
        d.text((cx + SS, cy + SS), str(i), font=f, fill=(0, 0, 0, 200), anchor="mm")
        d.text((cx, cy), str(i), font=f, fill=(244, 226, 150, 255), anchor="mm")
    return shrink(img, 10 * DIGIT_W, DIGIT_H)


def keys():
    img = canvas(2 * KEY_SIZE, KEY_SIZE)
    d = ImageDraw.Draw(img)
    for i, color in enumerate((GOLD, SILVER)):
        dark = shade(color, 0.55)
        cx = i * KEY_SIZE + 10
        ellipse(d, cx - 8, 3, cx + 8, 19, color, dark, 1.5)
        ellipse(d, cx - 3.5, 7.5, cx + 3.5, 14.5, (0, 0, 0, 0), dark, 1.5)
        box(d, cx - 2, 18, cx + 2, 30, color, dark, 1.2, 1)
        box(d, cx + 1, 24, cx + 7, 27, color, dark, 1, 1)
        box(d, cx + 1, 28, cx + 5, 31, color, dark, 1, 1)
    return shrink(img, 2 * KEY_SIZE, KEY_SIZE)


# The weapon in hand: WEAPON_FRAMES frames side by side, bottom center of the
# view. Frame 0 rests, 1 fires (muzzle flash), 2 kicks back, 3 settles.

def pistol_frame(dy, flash):
    img = canvas(WEAPON_SIZE, WEAPON_SIZE)
    d = ImageDraw.Draw(img)
    skin = (222, 170, 130, 255)
    steel = (88, 92, 100, 255)
    dark = (38, 40, 46, 255)
    if flash:
        pts = []
        for i in range(16):  # a star of 8 points
            r = flash if i % 2 == 0 else flash * 0.45
            a = i * math.pi / 8
            pts.append(((128 + r * math.sin(a)) * SS,
                        (62 + dy - r * math.cos(a)) * SS))
        d.polygon(pts, fill=(255, 214, 80, 235))
        ellipse(d, 112, 46 + dy, 144, 78 + dy, (255, 250, 220, 255))
    box(d, 90, 222 + dy, 166, 300 + dy, skin, shade(skin, 0.6), 3, 20)  # hand
    d.polygon([(x * SS, (y + dy) * SS) for x, y in
               ((104, 170), (152, 170), (158, 236), (110, 236))],
              fill=dark, outline=(10, 10, 12, 255), width=3 * SS)  # grip
    box(d, 106, 84 + dy, 150, 186 + dy, steel, dark, 3, 5)  # slide
    box(d, 112, 84 + dy, 144, 96 + dy, (150, 156, 166, 255), None, 1, 4)
    box(d, 118, 70 + dy, 138, 90 + dy, dark, None, 1, 3)  # barrel tip, sight
    box(d, 124, 98 + dy, 132, 176 + dy, (60, 64, 72, 255))  # groove
    box(d, 100, 196 + dy, 112, 236 + dy, skin, shade(skin, 0.6), 2, 5)  # thumb
    return shrink(img, WEAPON_SIZE, WEAPON_SIZE)


def pistol():
    strip = Image.new("RGBA", (WEAPON_FRAMES * WEAPON_SIZE, WEAPON_SIZE))
    for i, (dy, flash) in enumerate(((30, 0), (30, 44), (10, 24), (22, 0))):
        strip.alpha_composite(pistol_frame(dy, flash), (i * WEAPON_SIZE, 0))
    return strip


def main():
    for name, img in (
        ("assets/sprites/medkit.png", medkit()),
        ("assets/sprites/ammo.png", ammo()),
        ("assets/sprites/key_gold.png", key(GOLD)),
        ("assets/sprites/key_silver.png", key(SILVER)),
        ("assets/sprites/treasure.png", treasure()),
        ("assets/textures/door_gold.png", lock_door(GOLD)),
        ("assets/textures/door_silver.png", lock_door(SILVER)),
        ("assets/hud/status_bar.png", status_bar()),
        ("assets/hud/digits.png", digits()),
        ("assets/hud/keys.png", keys()),
        ("assets/hud/pistol.png", pistol()),
    ):
        img.save(name)
        print(name, img.size)


if __name__ == "__main__":
    main()
