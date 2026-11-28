"""Builds wall_clock/resources/images/menu_icon.png: the 25x25 menu icon, a small wall clock seen
a little from the right (its dark side showing), with the hands at 10:10.

  python -I tools/make_icon.py
"""
import math
from pathlib import Path

from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "wall_clock" / "resources" / "images" / "menu_icon.png"
SIZE = 25
S = 8  # drawn this many times larger, then scaled down

BLACK = (0, 0, 0, 255)
SIDE = (85, 85, 85, 255)    # GColorDarkGray
WHITE = (255, 255, 255, 255)
RED = (255, 0, 0, 255)


def main():
    big = SIZE * S
    im = Image.new("RGBA", (big, big), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    w, h = 21 * S, 24 * S  # a little narrower than tall: seen from the right
    x0, y0 = (big - w) // 2 - S, (big - h) // 2
    d.ellipse((x0 + 2 * S, y0, x0 + w + 2 * S, y0 + h), fill=SIDE)       # the rim's side
    d.ellipse((x0, y0, x0 + w, y0 + h), fill=BLACK)                      # front of the rim
    r = 2.6 * S
    d.ellipse((x0 + r, y0 + r, x0 + w - r, y0 + h - r), fill=WHITE)      # face
    cx, cy = x0 + w / 2, y0 + h / 2
    for i in range(12):  # hour ticks
        a = i * math.pi / 6
        ux, uy = math.sin(a) * (w / 2 - r), -math.cos(a) * (h / 2 - r)
        d.line((cx + ux * 0.78, cy + uy * 0.78, cx + ux * 0.95, cy + uy * 0.95), fill=BLACK,
               width=int(S * 1.1))
    for frac, length, width in ((10 / 12 + 10 / 720, 0.52, 2.9), (10 / 60, 0.8, 2.2)):
        a = frac * 2 * math.pi
        ux, uy = math.sin(a) * (w / 2 - r), -math.cos(a) * (h / 2 - r)
        d.line((cx, cy, cx + ux * length, cy + uy * length), fill=BLACK, width=int(S * width))
    d.ellipse((cx - 0.8 * S, cy - 0.8 * S, cx + 0.8 * S, cy + 0.8 * S), fill=RED)
    OUT.parent.mkdir(parents=True, exist_ok=True)
    im.resize((SIZE, SIZE), Image.LANCZOS).save(OUT)
    print(OUT.relative_to(ROOT))


if __name__ == "__main__":
    main()
