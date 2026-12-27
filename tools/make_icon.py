# MIT License - Copyright (c) fintonlabs.com
"""App icon from the rendered head:  uv run --with pillow tools/make_icon.py"""
from pathlib import Path
from PIL import Image, ImageDraw
A = Path(__file__).resolve().parent.parent / "assets"
S = 2048
im = Image.new("RGBA", (S, S), (0, 0, 0, 0)); d = ImageDraw.Draw(im)
d.rounded_rectangle((200, 200, 1848, 1848), 370, fill="#1a1a1a")
d.ellipse((370, 370, 1678, 1678), outline="#00d4aa", width=22)
h = Image.open(A / "head-top.png").resize((1420, 1420), Image.LANCZOS)
h = Image.merge("RGBA", [c.point(lambda v: min(255, int(v * 1.7))) for c in h.split()[:3]] + [h.split()[3]])
im.alpha_composite(h, (314, 324))
d = ImageDraw.Draw(im); x, y = 1024 + 654 * .766, 1024 - 654 * .643
d.ellipse((x - 118, y - 118, x + 118, y + 118), fill="#1a1a1a"); d.ellipse((x - 92, y - 92, x + 92, y + 92), fill="#00d4aa")
im.resize((1024, 1024), Image.LANCZOS).save(A / "icon.png", optimize=True)
