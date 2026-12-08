#!/usr/bin/env python3
"""Builds assets/hud/pistol.png from the six BMP frames of the weapon.

Run from the repository root: python3 tools/make_weapon.py
Needs Pillow. The frames (128x128, magenta background) are in
assets/guns/45_auto_handgun/: the rest frame, then the five of a shot, in
order. They are doubled (nearest neighbour) to WEAPON_W x WEAPON_H, the
magenta becomes transparent, and they are put side by side.
"""

from PIL import Image

DIR = "assets/guns/45_auto_handgun/"
NAMES = ["45_auto_handgun.bmp"] + ["45_auto_handgun(%d).bmp" % i for i in range(1, 6)]
KEY = (152, 0, 136)  # the background color
SIZE = 256  # WEAPON_W and WEAPON_H

strip = Image.new("RGBA", (len(NAMES) * SIZE, SIZE))
for i, name in enumerate(NAMES):
    img = Image.open(DIR + name).convert("RGBA")
    img.putdata([(0, 0, 0, 0) if p[:3] == KEY else p for p in img.getdata()])
    strip.paste(img.resize((SIZE, SIZE), Image.NEAREST), (i * SIZE, 0))
strip.save("assets/hud/pistol.png")
print("assets/hud/pistol.png", strip.size)
