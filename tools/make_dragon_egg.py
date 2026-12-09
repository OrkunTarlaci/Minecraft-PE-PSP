"""Dragon egg textures.

    python tools/make_dragon_egg.py <dragon_egg.png from the 1.8.9 jar>

  terrain.png (+ mipmaps) cell (12, 15): the egg texture (that cell held an
                                         unused frame)
  gui/gui_blocks.png icon 100:           a 32 x 32 isometric egg for the
                                         inventory, drawn from the same
                                         eight layers as the block model
Safe to run again.
"""
import os, sys
from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CELL = (12, 15)
ICON = 100
# the egg's layers (Java models/block/dragon_egg.json): x/z from..to, y from..to
LAYERS = [(6, 10, 15, 16), (5, 11, 14, 15), (5, 11, 13, 14), (3, 13, 11, 13),
          (2, 14, 8, 11), (1, 15, 3, 8), (2, 14, 1, 3), (3, 13, 0, 1)]


def solid(x, y, z):
    for a, b, y0, y1 in LAYERS:
        if y0 <= y < y1 and a <= x < b and a <= z < b:
            return True
    return False


def shade(c, k):
    return (int(c[0] * k), int(c[1] * k), int(c[2] * k), 255)


def icon(tex):
    out = Image.new('RGBA', (32, 32), (0, 0, 0, 0))
    px = out.load()
    # painter's order: far voxels first, low before high
    vox = [(x, y, z) for y in range(16) for z in range(16) for x in range(16) if solid(x, y, z)]
    vox.sort(key=lambda v: (v[0] + v[2], v[1]))
    for x, y, z in vox:
        sx = int(round(15.5 + (x - z) * 0.72))
        sy = int(round(19.0 + (x + z) * 0.36 - y * 1.15))
        top = not solid(x, y + 1, z)
        cols = []
        if top:
            cols.append(((0, 0), shade(tex.getpixel((x, z)), 1.0)))
        cols.append(((0, 1), shade(tex.getpixel((x, 15 - y)), 0.8)))
        cols.append(((1, 1), shade(tex.getpixel((z, 15 - y)), 0.6)))
        cols.append(((1, 0), shade(tex.getpixel((x, z)), 0.9 if top else 0.6)))
        for (dx, dy), c in cols:
            X, Y = sx + dx, sy + dy
            if 0 <= X < 32 and 0 <= Y < 32:
                px[X, Y] = c
    return out


def main():
    tex = Image.open(sys.argv[1]).convert('RGBA')
    assert tex.size == (16, 16)
    t = os.path.join(ROOT, 'data', 'images', 'terrain.png')
    atlas = Image.open(t).convert('RGBA')
    atlas.paste(tex, (CELL[0] * 16, CELL[1] * 16))
    atlas.save(t)
    for name, size in (('terrainMipMapLevel2.png', 8), ('terrainMipMapLevel3.png', 4)):
        p = os.path.join(ROOT, 'data', 'images', name)
        mip = Image.open(p).convert('RGBA')
        mip.paste(tex.resize((size, size), Image.BOX), (CELL[0] * size, CELL[1] * size))
        mip.save(p)
    g = os.path.join(ROOT, 'data', 'images', 'gui', 'gui_blocks.png')
    gui = Image.open(g).convert('RGBA')
    gui.paste(Image.new('RGBA', (32, 32), (0, 0, 0, 0)), ((ICON % 10) * 32, (ICON // 10) * 32))
    gui.paste(icon(tex), ((ICON % 10) * 32, (ICON // 10) * 32))
    gui.save(g)
    print('ok')


if __name__ == '__main__':
    main()
