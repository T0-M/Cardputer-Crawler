"""Draws the launcher icon: a stone archway opening onto a dark corridor, with a
monster letter waiting inside. Flat shapes with ink outlines, to sit beside the
CardputerZero launcher's own icons. Writes assets/icon_100.png and assets/icon_80.png.
usage: python3 tools/icon/make_icon.py   (needs Pillow)"""
from PIL import Image, ImageDraw, ImageFont
import os, sys

S = 4                      # supersampling
N = 100 * S
INK = (34, 26, 22, 255)
STONE = [(176, 160, 132, 255), (150, 134, 108, 255), (198, 184, 156, 255)]
DARK = (24, 20, 30, 255)
FLOOR = (70, 58, 50, 255)
AMBER = (255, 190, 60, 255)

def p(v): return int(v * S)

im = Image.new("RGBA", (N, N), (0, 0, 0, 0))
d = ImageDraw.Draw(im)

# outer stone block: rounded square
d.rounded_rectangle([p(6), p(6), p(94), p(94)], radius=p(18), fill=STONE[0], outline=INK, width=p(3.5))

# stone courses (staggered blocks) inside the rounded square
mask = Image.new("L", (N, N), 0)
ImageDraw.Draw(mask).rounded_rectangle([p(8), p(8), p(92), p(92)], radius=p(16), fill=255)
blocks = Image.new("RGBA", (N, N), (0, 0, 0, 0))
b = ImageDraw.Draw(blocks)
row_h = 14
for r, y in enumerate(range(6, 96, row_h)):
    off = 0 if r % 2 == 0 else 11
    for i, x in enumerate(range(-22 + off, 100, 22)):
        b.rectangle([p(x + 1), p(y + 1), p(x + 21), p(y + row_h - 1)], fill=STONE[(r + i) % 3])
        b.line([p(x), p(y), p(x), p(y + row_h)], fill=INK, width=p(1.6))
    b.line([p(0), p(y), p(100), p(y)], fill=INK, width=p(1.6))
im.paste(blocks, (0, 0), Image.composite(blocks, Image.new("RGBA", (N, N)), mask).split()[3])

# archway opening
ax0, ax1, ay_top, ay_bot = 28, 72, 24, 94
arch = [p(ax0), p(ay_top), p(ax1), p(ay_top + (ax1 - ax0))]
d.rectangle([p(ax0), p(ay_top + 22), p(ax1), p(ay_bot - 6)], fill=DARK)
d.pieslice(arch, 180, 360, fill=DARK)
# corridor floor in perspective
vx, vy = 50, 60
d.polygon([(p(ax0), p(ay_bot - 6)), (p(ax1), p(ay_bot - 6)), (p(56), p(vy)), (p(44), p(vy))], fill=FLOOR)
for t in (0.35, 0.62, 0.82):
    y = vy + (ay_bot - 6 - vy) * t
    xl = 44 + (ax0 - 44) * t; xr = 56 + (ax1 - 56) * t
    d.line([p(xl), p(y), p(xr), p(y)], fill=INK, width=p(1.4))
d.line([(p(ax0), p(ay_bot - 6)), (p(44), p(vy))], fill=INK, width=p(1.6))
d.line([(p(ax1), p(ay_bot - 6)), (p(56), p(vy))], fill=INK, width=p(1.6))
# far wall
d.rectangle([p(44), p(vy - 12), p(56), p(vy)], fill=(46, 38, 40, 255), outline=INK, width=p(1.4))
# arch outline and keystone
d.arc(arch, 180, 360, fill=INK, width=p(3.5))
d.line([p(ax0), p(ay_top + 22), p(ax0), p(ay_bot - 6)], fill=INK, width=p(3.5))
d.line([p(ax1), p(ay_top + 22), p(ax1), p(ay_bot - 6)], fill=INK, width=p(3.5))
d.polygon([(p(45), p(ay_top - 4)), (p(55), p(ay_top - 4)), (p(53), p(ay_top + 6)), (p(47), p(ay_top + 6))],
          fill=STONE[2], outline=INK, width=p(1.8))
# threshold step
d.rectangle([p(ax0 - 4), p(ay_bot - 7), p(ax1 + 4), p(ay_bot - 2)], fill=STONE[1], outline=INK, width=p(2))

# the waiting letter, drawn as a 5x8 bitmap so it matches the game's billboards
GLYPH = ["....", "...#", "...#", ".###", "#..#", "#..#", ".###"]   # 'd'
gx0, gy0, cell = 40.5, 41, 2.8
for gy, row in enumerate(GLYPH):
    for gx, c in enumerate(row):
        if c == "#":
            x, y = gx0 + gx * cell * 1.0, gy0 + gy * cell * 0.9
            d.rectangle([p(x - 1.1), p(y - 1.1), p(x + cell + 1.1), p(y + cell * 0.9 + 1.1)], fill=INK)
for gy, row in enumerate(GLYPH):
    for gx, c in enumerate(row):
        if c == "#":
            x, y = gx0 + gx * cell * 1.0, gy0 + gy * cell * 0.9
            d.rectangle([p(x), p(y), p(x + cell), p(y + cell * 0.9)], fill=AMBER)

out = sys.argv[1] if len(sys.argv) > 1 else "assets"
os.makedirs(out, exist_ok=True)
for size in (100, 80):
    im.resize((size, size), Image.LANCZOS).save(os.path.join(out, f"icon_{size}.png"))
im.resize((256, 256), Image.LANCZOS).save(os.path.join(out, "icon_256.png"))
print("wrote", out)
