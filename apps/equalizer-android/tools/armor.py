#!/usr/bin/env python3
"""Turns the owner's artwork (branch look, art/armor) into the pictures both Android apps carry.
   armor.py <art/armor folder> <res/drawable-nodpi folder>          needs Pillow and numpy
Each part is saved at the size a 1440 pixel wide phone shows it. The art is copyright (C) 2026 Hybrid Elite Mafia, all rights reserved."""
import sys
from collections import deque
from pathlib import Path
import numpy as np
from PIL import Image, ImageFilter

src, out = Path(sys.argv[1]), Path(sys.argv[2])
out.mkdir(parents=True, exist_ok=True)
load = lambda n: Image.open(src / n).convert("RGBA")
def save(im, name, scale=1.0, q=90):
    if scale != 1: im = im.convert("RGBa").resize((round(im.width * scale), round(im.height * scale)), Image.LANCZOS).convert("RGBA")
    if name == "armor_frame": im = im.convert("RGB")
    im.save(out / f"{name}.webp", quality=q, alpha_quality=95, method=6)

# The frame. The row of button holes is filled with plate, because every button brings its own rim.
f = np.asarray(load("frames/blank.png")).astype(np.float32)
y0, y1, x0, x1 = 2640, 2872, 138, 1302
patch, n = f[y0 - (y1 - y0):y0, x0:x1].copy(), 24
w = np.ones((y1 - y0, x1 - x0, 1), np.float32)
ramp = np.linspace(0, 1, n, dtype=np.float32)
w[:n] *= ramp[:, None, None]; w[-n:] *= ramp[::-1, None, None]; w[:, :6] *= ramp[:24:4][None, :, None]; w[:, -6:] *= ramp[:24:4][::-1][None, :, None]
f[y0:y1, x0:x1] = patch * w + f[y0:y1, x0:x1] * (1 - w)
black = np.zeros_like(f); black[..., 3] = 255
a = f[..., 3:] / 255
save(Image.fromarray((f * a + black * (1 - a)).clip(0, 255).astype(np.uint8)), "armor_frame", q=92)
print("plate color", f[600:2600, 260:1180, :3].mean((0, 1)).round(1))

# Rims: the dark corners outside the metal become see-through, so a rim can also sit on glass.
def rim(name):
    im = load(f"parts/{name}.png"); p = np.asarray(im).astype(np.int32)
    h, w = p.shape[:2]
    metal = (p[..., :3].max(2) > 58) & (p[..., 3] > 128)
    seen = np.zeros((h, w), bool); q = deque()
    for x in range(w): q += [(0, x), (h - 1, x)]
    for y in range(h): q += [(y, 0), (y, w - 1)]
    while q:
        y, x = q.popleft()
        if 0 <= y < h and 0 <= x < w and not seen[y, x] and not metal[y, x]:
            seen[y, x] = True; q += [(y + 1, x), (y - 1, x), (y, x + 1), (y, x - 1)]
    if seen[h // 2, w // 2]: raise SystemExit(f"{name}: the metal has a gap")
    if "round" in name:  # nothing but the ring
        yy, xx = np.mgrid[:h, :w]; seen |= np.hypot((xx - w / 2) / (w / 2), (yy - h / 2) / (h / 2)) > 1
    keep = Image.fromarray(((~seen) * 255).astype(np.uint8)).filter(ImageFilter.MaxFilter(5)).filter(ImageFilter.GaussianBlur(1.2))
    p[..., 3] = np.minimum(p[..., 3], np.asarray(keep))
    save(Image.fromarray(p.astype(np.uint8)), "armor_" + name.replace("-", "_"))
for r in ["rim-button", "rim-round", "rim-round-small", "rim-screen", "rim-slot", "rim-slot-wide", "rim-square", "rim-switch", "rim-window"]: rim(r)
save(load("parts/panel.png"), "armor_panel")

for name, k in {"button": .55, "button-lit-cyan": .55, "button-lit-orange": .55, "round": .58, "round-lit-cyan": .58, "round-lit-orange": .58, "knob-body": .67, "knob-line-cyan": .67,
                "knob-line-orange": .67, "slider-cap-cyan": .54, "slider-cap-orange": .54, "slider-cap-wide-orange": .42, "switch-off": .74, "switch-on": .74}.items():
    save(load(f"parts/{name}.png"), "armor_" + name.replace("-", "_"), k)
# There is no cyan cap for sideways sliders, so the orange one gets its light in the player's color.
p = np.asarray(load("parts/slider-cap-wide-orange.png")).astype(np.float32)
top, low = p[..., :3].max(2), p[..., :3].min(2)
s = np.where(top > 0, (top - low) / np.maximum(top, 1), 0)[..., None]
s = np.where(s > .12, s, 0)
cyan = low[..., None] + (top - low)[..., None] * np.array([.0, .89, 1.0], np.float32)
p[..., :3] = np.where(s > 0, cyan, p[..., :3])
save(Image.fromarray(p.clip(0, 255).astype(np.uint8)), "armor_slider_cap_wide_cyan", .42)
print("bytes", sum(x.stat().st_size for x in out.glob("armor_*.webp")))
