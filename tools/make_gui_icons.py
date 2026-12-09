"""Isometric 32x32 inventory icons for blocks that had only a flat sprite.

    python tools/make_gui_icons.py

Reads data/images/terrain.png and paints cubes into free cells (index 91 and
up) of data/images/gui/gui_blocks.png, in the same projection and shading as
the shipped icons (top 1.0, left 0.74, right 0.5). Only those cells are
written, so the script can be run again at any time (also after
make_mob_textures.py, which rebuilds gui_blocks.png from its backup).
"""
from PIL import Image

T = Image.open('data/images/terrain.png').convert('RGBA')
GUI_PATH = 'data/images/gui/gui_blocks.png'
gui = Image.open(GUI_PATH).convert('RGBA')

# index: (top tile, side tile, height in 1/16, see-through)
ICONS = {
    91: ((8, 6), (8, 6), 16, False),     # soul sand
    92: ((10, 1), (10, 1), 16, False),   # nether quartz ore
    93: ((15, 10), (15, 10), 16, False), # end stone
    94: ((10, 8), (11, 8), 13, False),   # end portal frame
    95: ((1, 4), (1, 4), 16, True),      # monster spawner (cage)
    96: ((6, 10), (6, 11), 12, False),   # enchanting table
    97: ((10, 9), (11, 8), 13, False),   # end portal frame with an eye
    98: ((1, 0), (1, 0), 1, False),      # stone pressure plate
    99: ((4, 0), (4, 0), 1, False),      # wooden pressure plate
}

SHADE = {'top': 1.0, 'left': 0.74, 'right': 0.5, 'back': 0.6, 'bottom': 0.45}


def tile(cr):
    c, r = cr
    return T.crop((c * 16, r * 16, c * 16 + 16, r * 16 + 16))


def face(out, tex, origin, a, b, shade, v0=0.0, v1=1.0):
    """Paints tex over the parallelogram origin + s*a + t*b (s, t in [0, 1)).
    s runs along the texture's x, t along its y from v0 to v1."""
    det = a[0] * b[1] - a[1] * b[0]
    for py in range(32):
        for px in range(32):
            x, y = px + 0.5 - origin[0], py + 0.5 - origin[1]
            s = (x * b[1] - y * b[0]) / det
            t = (a[0] * y - a[1] * x) / det
            if not (0 <= s < 1 and 0 <= t < 1):
                continue
            tx = min(15, int(s * 16))
            ty = min(15, int((v0 + t * (v1 - v0)) * 16))
            r, g, bl, al = tex.getpixel((tx, ty))
            if al < 128:
                continue
            out.putpixel((px, py), (int(r * shade), int(g * shade), int(bl * shade), 255))


def cube(top, side, h, see_through):
    out = Image.new('RGBA', (32, 32), (0, 0, 0, 0))
    dy = (16 - h)          # a shorter block drops its top face
    tt, st = tile(top), tile(side)
    v0 = (16 - h) / 16.0   # sides show the lower part of the tile
    if see_through:        # inner faces of a cage show through its gaps
        face(out, st, (2, 24), (14, 7), (0, -16), SHADE['bottom'] * 0 + SHADE['back'])
        face(out, st, (16, 1), (-14, 7), (0, 16), SHADE['back'])
        face(out, st, (16, 1), (14, 7), (0, 16), SHADE['back'])
        face(out, tt, (16, 17), (14, 7), (-14, 7), SHADE['bottom'])
    face(out, st, (2, 8 + dy), (14, 7), (0, h), SHADE['left'], v0, 1.0)
    face(out, st, (16, 15 + dy), (14, -7), (0, h), SHADE['right'], v0, 1.0)
    face(out, tt, (16, 1 + dy), (14, 7), (-14, 7), SHADE['top'])
    return out


for idx, (top, side, h, see) in ICONS.items():
    x, y = (idx % 10) * 32, (idx // 10) * 32
    gui.paste(Image.new('RGBA', (32, 32), (0, 0, 0, 0)), (x, y))
    gui.paste(cube(top, side, h, see), (x, y))

# lava bucket (flat icon 146) from the 160 px reference art, one sample per 10 px cell
import os
LAVA = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'Minecraft tüm herşey', 'minecraft main', 'Lava_Bucket_JE2_BE2.png')
if os.path.exists(LAVA):
    src = Image.open(LAVA).convert('RGBA')
    k = src.width // 16
    lava = Image.new('RGBA', (16, 16))
    for yy in range(16):
        for xx in range(16):
            lava.putpixel((xx, yy), src.getpixel((xx * k + k // 2, yy * k + k // 2)))
    i = 146
    gui.paste(Image.new('RGBA', (16, 16), (0, 0, 0, 0)), ((i & 31) * 16, (27 + (i >> 5)) * 16))
    gui.paste(lava, ((i & 31) * 16, (27 + (i >> 5)) * 16))

# glowstone rendered the same way, for checking the projection against cell 54
check = cube((9, 6), (9, 6), 16, False)
gui.save(GUI_PATH)
prev = Image.new('RGBA', (32 * 9, 32), (60, 60, 60, 255))
prev.paste(gui.crop((128, 160, 160, 192)), (0, 0), gui.crop((128, 160, 160, 192)))
prev.paste(check, (32, 0), check)
for i, idx in enumerate(ICONS):
    c = gui.crop(((idx % 10) * 32, (idx // 10) * 32, (idx % 10) * 32 + 32, (idx // 10) * 32 + 32))
    prev.paste(c, (64 + i * 32, 0), c)
prev.resize((32 * 9 * 4, 128), Image.NEAREST).save('tools/gui_icons_preview.png')
print('gui icons written:', sorted(ICONS))
