# HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
"""The night round the truck, from numbers: what the chrome mirrors. python sky.py <what the chrome mirrors.exr> <what you see overhead.exr>"""
import sys
import bpy
import numpy as np
W, H = 2048, 1024; r = np.random.default_rng(7)
u, v = np.meshgrid((np.arange(W) + .5) / W, (np.arange(H) + .5) / H); lon = u * 2 * np.pi - np.pi; lat = (v - .5) * np.pi  # v up
img = np.zeros((H, W, 3)); up = np.clip(lat / (np.pi / 2), 0, 1)[..., None]; down = (lat < 0)[..., None]
img += np.array([.006, .010, .024]) * (1 - up * .6)
def soft(a, w): return np.exp(-(a / w) ** 2)
def wrap(a): return (a + np.pi) % (2 * np.pi) - np.pi
for at, width, c in ((.2, .9, (.10, .020, .075)), (2.4, .7, (.02, .05, .11)), (-1.7, .8, (.060, .018, .040)), (-2.9, .6, (.06, .012, .08))):  # glow of far towns
    img += (soft(wrap(lon - at), width) * np.exp(-np.abs(lat) / .16))[..., None] * np.array(c) * 1.5
cl = np.zeros((H, W))  # low clouds that catch the glow
for k in range(5):
    f = 2 ** k; a = r.random((6 * f + 1, 12 * f)); y = v * 6 * f; x = u * 12 * f; yi, xi = y.astype(int), x.astype(int); fy, fx = y - yi, x - xi; fy, fx = fy * fy * (3 - 2 * fy), fx * fx * (3 - 2 * fx); g = lambda i, j: a[np.minimum(yi + i, 6 * f), (xi + j) % (12 * f)]
    cl += ((g(0, 0) * (1 - fx) + g(0, 1) * fx) * (1 - fy) + (g(1, 0) * (1 - fx) + g(1, 1) * fx) * fy) / f
cl = np.clip((cl / 1.94 - .45) * 3, 0, 1); img += (cl * np.exp(-np.clip(lat, 0, 2) / .45) * (lat > 0))[..., None] * np.array([.040, .022, .042])
plain = img.copy()
pal = np.array([(1, .55, .16), (1, .72, .38), (.35, .75, 1), (1, .18, .5), (.55, .3, 1), (1, .95, .85)])
for k in range(260):  # small lights along the horizon
    a, b = r.uniform(-np.pi, np.pi), abs(r.normal(0, .07)) + .005; s = r.uniform(.003, .011); m = (np.abs(wrap(lon - a)) < s * 5) & (np.abs(lat - b) < s * 5)
    img[m] += soft(wrap(lon - a)[m], s)[:, None] * soft((lat - b)[m], s)[:, None] * pal[r.integers(len(pal))] * r.uniform(1.5, 9)
# long soft lights up high, along the road: they give the chrome its long streaks
d = np.stack([np.cos(lat) * np.cos(lon), np.sin(lat), np.cos(lat) * np.sin(lon)], -1); t = 1 / np.maximum(d[..., 1], 1e-3); px, pz = d[..., 0] * t, d[..., 2] * t; above = d[..., 1] > .05
for z, w, c in ((-1.5, .10, (1, .62, .28)), (1.7, .07, (.45, .7, 1))):
    seg = (np.sin(px * 2.2) > -.35) * 1.0
    img += (soft(pz - z, w) * seg * above * np.exp(-np.abs(px) / 6))[..., None] * np.array(c) * 5.0
for name, x, w in (("sky", img, W), ("plain", plain, W)):
    x = np.where(down, x[::-1] * np.array([.16, .16, .18]) + np.array([.003, .003, .005]), x); o = np.ones((H, W, 4), np.float32); o[..., :3] = x
    i = bpy.data.images.new(name, W, H, float_buffer=True); i.colorspace_settings.name = "Non-Color"; i.pixels.foreach_set(o.ravel()); i.filepath_raw = sys.argv[1 if name == "sky" else 2]; i.file_format = "OPEN_EXR"; i.save(); print(name, x.mean(), x.max())
