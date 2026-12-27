# MIT License - Copyright (c) fintonlabs.com
"""Ray-marches the Headcase head into the images the plugin embeds.

    uv run --with numpy --with pillow tools/render_head.py

Axes: x = listener's right, y = forwards, z = up. Units are roughly centimetres.
Each view is orthographic and covers SPAN units, so the plugin can place it to scale.
"""
import os, sys
os.environ.setdefault('OMP_NUM_THREADS', '1'); os.environ.setdefault('VECLIB_MAXIMUM_THREADS', '1')
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path
import numpy as np
from PIL import Image

SPAN = 34.0
OUT = Path(__file__).resolve().parent.parent / "assets"

def ell(p, c, r):
    q = p - np.array(c, np.float32); r = np.array(r, np.float32)
    k0 = np.linalg.norm(q / r, axis=-1); k1 = np.linalg.norm(q / (r * r), axis=-1)
    return k0 * (k0 - 1) / np.maximum(k1, 1e-6)

def cone(p, a, b, ra, rb):
    a = np.array(a, np.float32); b = np.array(b, np.float32); ab = b - a
    t = np.clip(((p - a) @ ab) / (ab @ ab), 0, 1)
    return np.linalg.norm(p - a - t[..., None] * ab, axis=-1) - (ra + (rb - ra) * t)

def smin(a, b, k):
    h = np.maximum(k - np.abs(a - b), 0) / k
    return np.minimum(a, b) - h * h * k * .25

def smax(a, b, k): return -smin(-a, -b, k)

def ears(p):
    q = np.stack([np.abs(p[..., 0]), p[..., 1], p[..., 2]], -1)
    # turn the ear out from the skull, and lean it back
    q = q - np.array([7.5, -.9, -.6], np.float32)
    a = .42; c, s = np.cos(a), np.sin(a)
    q = np.stack([c*q[..., 0] + s*q[..., 1], -s*q[..., 0] + c*q[..., 1], q[..., 2]], -1)
    a = -.2; c, s = np.cos(a), np.sin(a)
    q = np.stack([q[..., 0], c*q[..., 1] - s*q[..., 2], s*q[..., 1] + c*q[..., 2]], -1)
    d = smin(ell(q, (.5, -.7, .8), (.8, 2.1, 2.7)), ell(q, (.4, .1, -2.0), (.7, 1.2, 1.5)), 1.2)
    d = smax(d, -ell(q, (1.3, -.5, .8), (.85, 1.35, 1.9)), .35)   # the bowl
    d = smin(d, ell(q, (.7, -.2, .9), (.5, .45, 1.3)), .5)        # the inner ridge
    return smin(d, ell(q, (.6, .9, -.5), (.5, .5, .7)), .4)       # the tragus

def skull(p):
    m = np.stack([np.abs(p[..., 0]), p[..., 1], p[..., 2]], -1)
    d = ell(p, (0, -1.0, 3.2), (7.5, 9.6, 8.4))
    d = smin(d, ell(p, (0, 3.0, -3.0), (6.1, 6.2, 8.2)), 3)
    d = smin(d, ell(p, (0, 6.6, -9.6), (2.9, 2.3, 1.9)), 3)       # chin
    d = smin(d, cone(m, (5.0, -.5, -6.2), (1.5, 6.3, -9.6), 1.5, 1.4), 2.5)  # jaw
    d = smin(d, ell(m, (2.9, 7.4, 1.9), (2.7, 1.3, .8)), 1.5)     # brow
    d = smin(d, ell(m, (3.9, 6.3, -2.6), (1.8, 1.7, 1.3)), 2)     # cheek
    d = smax(d, -ell(m, (3.0, 9.9, .2), (1.9, 1.9, 1.2)), 1.4)    # eye socket
    d = smin(d, ell(m, (3.0, 7.0, .1), (1.5, 1.35, 1.1)), .4)     # eye
    d = smin(d, cone(p, (0, 8.2, .9), (0, 10.0, -2.9), .55, .95), 1.2)  # nose
    d = smin(d, ell(m, (.95, 9.0, -3.2), (.75, .9, .65)), .7)     # nostril wing
    d = smin(d, ell(p, (0, 8.7, -5.6), (2.1, 1.0, .5)), .7)       # lips
    d = smin(d, ell(p, (0, 8.5, -6.7), (1.8, 1.0, .6)), .6)
    n = cone(p, (0, -2.6, -7), (0, -4.2, -20), 5.2, 5.7)
    return smin(d, n, 2.5)

def scene(p): return smin(skull(p), ears(p), .7)

def march(o, d, steps=90):
    t = np.zeros(o.shape[:-1], np.float32); live = np.ones(t.shape, bool)
    for _ in range(steps):
        idx = np.nonzero(live)[0]
        if not len(idx): break
        dist = scene(o[idx] + t[idx, None] * d)
        t[idx] += dist * .85
        live[idx] = (dist > .004) & (t[idx] < 70)
    return t, t < 60

def tile(args):
    view, size, y0, y1 = args
    ys, xs = np.mgrid[y0:y1, 0:size].astype(np.float32)
    u = ((xs + .5) / size - .5) * SPAN; v = (.5 - (ys + .5) / size) * SPAN
    if view == "top":  o = np.stack([u, v, np.full_like(u, 30)], -1); d = np.array([0, 0, -1], np.float32)
    else:              o = np.stack([np.full_like(u, 30), u, v], -1); d = np.array([-1, 0, 0], np.float32)
    o = o.reshape(-1, 3)
    # only the rays that can meet the head: everything else stays a miss
    box = (np.abs(o[:, 0]) < 11) & (np.abs(o[:, 1]) < 13.5) if view == "top" else (np.abs(o[:, 1]) < 13.5) & (np.abs(o[:, 2]) < 13)
    if view == "side": box |= (o[:, 2] < 0) & (np.abs(o[:, 1]) < 13.5)
    t = np.full(len(o), 99, np.float32); hit = np.zeros(len(o), bool)
    if box.any(): t[box], hit[box] = march(o[box], d)
    p = o + t[:, None] * d
    e = .03; n = np.zeros_like(p); q = p[hit]
    for i in range(3):
        h = np.zeros(3, np.float32); h[i] = e
        if len(q): n[hit, i] = scene(q + h) - scene(q - h)
    n /= np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-6)
    ear = np.zeros(len(o), np.float32)
    if len(q): ear[hit] = np.clip((skull(q) - .12) / .35, 0, 1)
    shape = (y1 - y0, size)
    return [a.reshape(shape + a.shape[1:]) for a in (p, n, hit.astype(np.float32), ear)]

def render(view, size, pool):
    big = size * 2; step = 48
    parts = list(pool.map(tile, [(view, big, y, min(y + step, big)) for y in range(0, big, step)]))
    p, n, hit, ear = [np.concatenate(x) for x in zip(*parts)]
    key = np.array([-.45, .35, .82] if view == "top" else [.62, .35, .70]); key /= np.linalg.norm(key)
    facing = n[..., 2] if view == "top" else n[..., 0]
    lam = np.clip(n @ key, 0, 1); rim = np.clip(1 - facing, 0, 1) ** 3
    base = .085 + .20 * lam ** 1.3 + .10 * rim
    # contour lines: slices through the head, constant width on screen
    # each view is sliced along its own depth, like a map
    h = p[..., 2] / .75 if view == "top" else p[..., 0] / .75
    px = SPAN / big
    slope = np.hypot(*np.gradient(h)) / px
    f = np.abs((h + .5) % 1 - .5)
    w = f / np.maximum(slope, .02) / px
    line = np.clip(1.9 - w, 0, 1) * np.clip(slope * 6, 0, 1) * np.clip(3.5 - slope * .22, .25, 1)
    lum = base + line * (.10 + .40 * lam + .12 * rim)
    rgb = np.clip(lum, 0, 1)[..., None] * np.array([1.0, .985, .96])
    if view == "side": hit = hit * np.clip((1 - (np.arange(big) + .5) / big) / .2, 0, 1)[:, None]   # the neck fades out
    im = np.concatenate([rgb, hit[..., None]], -1)
    def save(arr, name):
        a = Image.fromarray((np.clip(arr, 0, 1) * 255).astype(np.uint8), "RGBA").resize((size, size), Image.LANCZOS)
        a.save(OUT / name, optimize=True)
    save(im, f"head-{view}.png")
    # white, alpha = ear: the plugin tints these with the level at each ear
    side = p[..., 0]
    glow = ear * (.35 + .65 * lam)
    for name, m in ((("left", side < 0), ("right", side > 0)) if view == "top" else (("right", side > 0),)):
        a = np.ones(im.shape); a[..., 3] = glow * m
        save(a, f"ear-{view}-{name}.png")

if __name__ == "__main__":
    size = int(sys.argv[1]) if len(sys.argv) > 1 else 900
    with ProcessPoolExecutor(6) as pool:
        for v in ("top", "side"): render(v, size, pool)
