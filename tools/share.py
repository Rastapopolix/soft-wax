#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""docs/img/share.png (1200 x 630), the picture a link to the site shows: the sleeve (logo.png) and the screen (screen-mosaic.png,
make screens). python3 tools/share.py"""
from pathlib import Path
from PIL import Image
I = Path(__file__).resolve().parent.parent / "docs/img"
o = Image.new("RGB", (1200, 630), "#e8e0cc")
o.paste(Image.open(I / "logo.png").convert("RGB").resize((480, 480), 0), (80, 75))
o.paste("#080808", (628, 63, 1132, 567))                      # (a margin round the screen, as its bezel)
o.paste(Image.open(I / "screen-mosaic.png").convert("RGB").resize((480, 480), 0), (640, 75))
o.quantize(16, dither=Image.Dither.NONE).save(I / "share.png", optimize=True)
