#!/usr/bin/env python3
"""Cuts the status bar images out of assets/hud/hud.png, the sheet of
Wolfenstein 3D's HUD, and enlarges them (nearest neighbour) by HUD_SCALE.

Run from the repository root: python3 tools/make_hud.py
Needs Pillow. Writes in assets/hud/: status_bar.png (the 320x40 bar),
digits.png (0 to 9, 8x16 each), keys.png (gold, silver, 8x16 each),
faces.png (24 faces of 24x32: three per health level from the healthiest to
the most hurt, 21 in all, then the grin, the dead face and the gray one) and
weapon_icon.png (the pistol, 48x24). HUD_SCALE is the one of hds/raycaster.h:
the bar must come out WIN_X wide.
"""

from PIL import Image

HUD_SCALE = 4
SHEET = "assets/hud/hud.png"

sheet = Image.open(SHEET).convert("RGBA")


def cut(x, y, w, h):
    return sheet.crop((x, y, x + w, y + h))


def strip(parts):
    w, h = parts[0].size
    out = Image.new("RGBA", (w * len(parts), h))
    for i, part in enumerate(parts):
        out.paste(part, (i * w, 0))
    return out


def save(name, img):
    img = img.resize((img.width * HUD_SCALE, img.height * HUD_SCALE), Image.NEAREST)
    img.save("assets/hud/" + name)
    print("assets/hud/" + name, img.size)


save("status_bar.png", cut(1, 1, 320, 40))
save("digits.png", strip([cut(301 + 9 * i, 75, 8, 16) for i in range(10)]))
save("keys.png", strip([cut(310, 92, 8, 16), cut(319, 92, 8, 16)]))
save("faces.png", strip([cut(1 + 25 * i, 42, 24, 32) for i in range(12)]
                        + [cut(1 + 25 * i, 75, 24, 32) for i in range(12)]))
save("weapon_icon.png", cut(226, 134, 48, 24))
