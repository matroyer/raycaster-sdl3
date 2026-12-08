#!/usr/bin/env python3
"""Generates the placeholder images of the pickups and the locked doors.

Run from the repository root: python3 tools/make_placeholders.py
Needs Pillow. The images are drawn at 4x and shrunk, for smooth edges.
Replace them with real art whenever it exists: only the sizes matter. (The
status bar's images come from tools/make_hud.py.)
"""

import math

from PIL import Image, ImageDraw, ImageFont

SS = 4  # supersampling factor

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


def main():
    for name, img in (
        ("assets/sprites/medkit.png", medkit()),
        ("assets/sprites/ammo.png", ammo()),
        ("assets/sprites/key_gold.png", key(GOLD)),
        ("assets/sprites/key_silver.png", key(SILVER)),
        ("assets/sprites/treasure.png", treasure()),
        ("assets/textures/door_gold.png", lock_door(GOLD)),
        ("assets/textures/door_silver.png", lock_door(SILVER)),
    ):
        img.save(name)
        print(name, img.size)


if __name__ == "__main__":
    main()
