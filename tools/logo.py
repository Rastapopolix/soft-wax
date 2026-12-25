#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Soft Wax's logo: the power-on picture as it stands when drawn (app/boot_picture.h), each pixel a crisp square.
  python3 tools/logo.py      writes into docs/img (needs Pillow):
  logo.svg, logo.png (1200 x 1200)   the picture
  icon.svg, icon.png (512 x 512)     the same stroke drawn for 64 pixels and less: no words, no dirt, four grooves
  icon-night.svg, icon-night.png     side B's icon, for the site by night: the family's logo, white on black
  hub-card.png (960 x 960)           the picture at the size of Tessera's card for the FM-1 Firmware Hub"""
import math
import re
from pathlib import Path
from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parents[1]
INK, PAPER = "#080808", "#e8e0cc"
WHITE = "#F0F0F0"                                        # (side B's, in Tessera's inks)
text = (ROOT / "app/boot_picture.h").read_text()
b = bytes(int(v) for v in re.search(r"= \{(.*?)\};", text, re.S).group(1).replace("\n", "").split(",") if v.strip())
assert len(b) == 7200


def on(x, y):
    return b[30 * y + (x >> 3)] >> (x & 7) & 1


def icon(x, y):                                          # 32 x 32: the stroke from its foot round, wet to dry
    dx, dy = x - 15.5, y - 15.5
    r, s = math.hypot(dx, dy), (math.atan2(dx, -dy) / math.tau - 0.555) % 1
    if r < 1.6:
        return 1                                         # the spindle hole
    if not 5.6 + 2.5 * max(0, (s - 0.6) / 0.4) <= r <= 15.4 - 0.8 * s or s > 0.915:
        return 0
    lane = int(r)
    dry = {7: 0.50, 9: 0.34, 11: 0.56, 13: 0.26, 8: 0.86, 10: 0.80, 12: 0.90, 14: 0.93, 6: 0.80, 5: 0.7, 15: 0.9}
    return int(s < dry[lane])                            # every other groove runs dry early


def bside():
    """Side B's icon, 32 x 32 (round, not pixels): the brush's three grooves, wet, then breaking up as it runs dry, and the
    spindle. As curves (r, from, to, width, in degrees), so the SVG and the picture are the same drawing."""
    for r, a, b in ((13, 118, 318), (9.6, 126, 312), (6.2, 122, 306)):
        yield r, a, b, 2.3
        k, n = 9.5 * 13 / r / 1.35, 0
        q = b + k * .45
        while q < b + 118:
            yield r, q, q + max(k * (.66 - n * .05), k * .3), 2.3 - n * .08
            q, n = q + k * (1 + n * .06), n + 1


def night_svg(name):
    p = lambda r, d: f"{16 + r * math.cos(math.radians(d)):.2f} {16 + r * math.sin(math.radians(d)):.2f}"
    arcs = "".join(f'<path d="M{p(r, a)}A{r} {r} 0 {int(b - a > 180)} 1 {p(r, b)}" stroke-width="{w:.2f}"/>' for r, a, b, w in bside())
    (out / name).write_text(
        '<svg xmlns="http://www.w3.org/2000/svg" width="32" height="32" viewBox="0 0 32 32" role="img" aria-label="Soft Wax, side B">'
        f'<path fill="#000" d="M0 0h32v32H0z"/><g fill="none" stroke="{WHITE}">{arcs}</g><path fill="{WHITE}" d="M14.8 14.8h2.4v2.4h-2.4z"/></svg>\n')


def night_picture(n):
    k = n * 4 / 32                                       # (drawn four times as large, then reduced)
    im = Image.new("RGB", (n * 4, n * 4), "#000")
    d = ImageDraw.Draw(im)
    for r, a, b, w in bside():
        q = [a + (b - a) * i / 90 for i in range(91)]
        d.polygon([((16 + (r + o) * math.cos(math.radians(v))) * k, (16 + (r + o) * math.sin(math.radians(v))) * k)
                   for o, vs in ((w / 2, q), (-w / 2, q[::-1])) for v in vs], fill=WHITE)
    d.rectangle([14.8 * k, 14.8 * k, 17.2 * k - 1, 17.2 * k - 1], fill=WHITE)
    return im.resize((n, n), Image.LANCZOS)


def svg(name, n, px):
    # width and height as well as the viewBox: Safari draws an SVG with no size of its own into a canvas at 300 x 150,
    # which squashed the project page's brush-stroke animation sideways on iPhones
    path = []
    for y in range(n):
        x = 0
        while x < n:
            e = x
            while e < n and px(e, y):
                e += 1
            if e > x:
                path.append(f"M{x} {y}h{e - x}v1H{x}z")
            x = e + 1
    (out / name).write_text(
        f'<svg xmlns="http://www.w3.org/2000/svg" width="{n}" height="{n}" viewBox="0 0 {n} {n}" shape-rendering="crispEdges" role="img" '
        f'aria-label="Soft Wax"><path fill="{PAPER}" d="M0 0h{n}v{n}H0z"/><path fill="{INK}" d="{"".join(path)}"/></svg>\n')


def picture(n, px, scale):
    im = Image.new("P", (n, n))
    im.putpalette([int(c[i:i + 2], 16) for c in (PAPER, INK) for i in (1, 3, 5)])
    im.putdata([px(x, y) for y in range(n) for x in range(n)])
    return im.resize((n * scale, n * scale), Image.NEAREST)


out = ROOT / "docs/img"
out.mkdir(parents=True, exist_ok=True)
svg("logo.svg", 240, on)
svg("icon.svg", 32, icon)
picture(240, on, 5).save(out / "logo.png")
picture(32, icon, 16).save(out / "icon.png")
night_svg("icon-night.svg")
night_picture(512).save(out / "icon-night.png")
picture(240, on, 4).save(out / "hub-card.png")
