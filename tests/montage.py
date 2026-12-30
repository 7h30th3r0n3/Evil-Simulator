#!/usr/bin/env python3
"""montage.py out.png [-c cols] [-s scale] a.rgba b.rgba ...: contact sheet of raw 240x135 screenshots."""
import sys, os
from PIL import Image, ImageDraw
a = sys.argv[1:]; out = a.pop(0); cols, sc = 4, 1
while a and a[0] in ("-c", "-s"):
    k = a.pop(0); v = int(a.pop(0)); cols, sc = (v, sc) if k == "-c" else (cols, v)
W, H = 240 * sc, 135 * sc; rows = (len(a) + cols - 1) // cols
im = Image.new("RGB", (cols * (W + 6), rows * (H + 18)), (60, 60, 60)); d = ImageDraw.Draw(im)
for i, f in enumerate(a):
    s = Image.frombytes("RGBA", (240, 135), open(f, "rb").read()).convert("RGB").resize((W, H), Image.NEAREST)
    x, y = i % cols * (W + 6), i // cols * (H + 18); im.paste(s, (x, y + 14)); d.text((x + 2, y + 1), os.path.basename(f)[:-5], fill=(255, 255, 0))
im.save(out)
