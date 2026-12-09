"""Draws the textures of the blocks MCPSP adds (Nether portal, quartz ore, End
portal and portal frame) into data/images/terrain.png and refreshes the two
mipmap levels. Original pixel art made procedurally; run from the repo root:

    python tools/make_textures.py
"""
import random
from PIL import Image

T = 'data/images/terrain.png'
SRC = 'tools/terrain_orig_backup.png'   # pristine atlas, so reruns are stable

atlas = Image.open(SRC).convert('RGBA')
rnd = random.Random(1234)


def tile(col, row):
    return atlas.crop((col * 16, row * 16, col * 16 + 16, row * 16 + 16))


def put(col, row, img):
    atlas.paste(img, (col * 16, row * 16))


def clamp(v):
    return max(0, min(255, int(v)))


# --- Nether portal (9,1): the modern look, an opaque violet swirl with soft
# lighter blotches (matches the reference the user sent)
import math
noise = [[rnd.random() for _ in range(16)] for _ in range(16)]
def smooth(x, y):   # 3x3 box blur on a wrapping grid, for cloudy blotches
    return sum(noise[(y + j) % 16][(x + i) % 16] for i in (-1, 0, 1) for j in (-1, 0, 1)) / 9.0
PAL = [(96, 30, 184), (126, 52, 222), (150, 78, 240), (176, 112, 250), (206, 150, 255)]
portal = Image.new('RGBA', (16, 16))
for y in range(16):
    for x in range(16):
        cx, cy = x - 7.5, y - 7.5
        r = math.hypot(cx, cy)
        a = math.atan2(cy, cx)
        swirl = math.sin(a * 2 + r * 0.8) * 0.5 + 0.5
        v = swirl * 0.45 + smooth(x, y) * 0.75 - 0.1
        k = max(0, min(len(PAL) - 1, int(v * len(PAL))))
        portal.putpixel((x, y), PAL[k] + (255,))
put(9, 1, portal)

# --- Nether quartz ore (10,1): netherrack with white crystals --------------
q = tile(7, 6).copy()
for _ in range(7):
    x, y = rnd.randrange(1, 14), rnd.randrange(1, 14)
    for dx, dy in ((0, 0), (1, 0), (0, 1), (1, 1)):
        if rnd.random() < 0.85:
            shade = rnd.choice((235, 220, 250))
            q.putpixel((x + dx, y + dy), (shade, shade - 8, shade - 14, 255))
put(10, 1, q)

# --- End portal (7,10): black with faint teal and violet stars -------------
ep = Image.new('RGBA', (16, 16), (8, 10, 18, 255))
for _ in range(26):
    x, y = rnd.randrange(16), rnd.randrange(16)
    ep.putpixel((x, y), rnd.choice(((30, 90, 90, 255), (60, 140, 130, 255),
                                    (90, 50, 140, 255), (170, 220, 210, 255))))
put(7, 10, ep)

# --- End portal + frame from the user's reference pictures -----------------
import os
END = os.path.join(os.path.expanduser('~'), 'Desktop', 'End')
end_stone = tile(15, 10)


def sample_quad(img, o, ex, ey, rows=16):
    """16 x rows texture sampled on the parallelogram o + u*ex + v*ey."""
    out = Image.new('RGBA', (16, rows))
    for v in range(rows):
        for u in range(16):
            fx = o[0] + (u + 0.5) / 16 * ex[0] + (v + 0.5) / rows * ey[0]
            fy = o[1] + (u + 0.5) / 16 * ex[1] + (v + 0.5) / rows * ey[1]
            r, g, b, a = img.getpixel((int(fx), int(fy)))
            out.putpixel((u, v), (r, g, b, 255))
    return out


if os.path.isdir(END):
    # End portal: first frame of the animated picture, a flat rhombus
    gif = Image.open(os.path.join(END, '150px-End_Portal_JE8.gif')); gif.seek(0)
    gif = gif.convert('RGBA')
    put(7, 10, sample_quad(gif, (75, 21), (66, 33), (-66, 33)))

    # frame top: the 16 x 16 block sprite as is
    top = Image.open(os.path.join(END, 'BlockSprite_end-portal-frame-sideways.png')).convert('RGBA')
    put(10, 8, top)
    # filled: the Eye of Ender sits in the socket
    eye = Image.open(os.path.join(END, 'Eye_of_Ender_JE2_BE2.png')).convert('RGBA').resize((8, 8), Image.BOX)
    top_eye = top.copy()
    for y in range(8):
        for x in range(8):
            c = eye.getpixel((x, y))
            if c[3] > 100: top_eye.putpixel((4 + x, 4 + y), c[:3] + (255,))
    put(10, 9, top_eye)

    # side: the left face of the isometric render, brightened back to the
    # unshaded colour by matching its end stone part to the real end stone
    iso = Image.open(os.path.join(END, '150px-End_Portal_Frame_(S)_JE7.webp')).convert('RGBA')
    side = sample_quad(iso, (8, 49), (67, 33), (0, 66))
    def mean(img, box):
        px = [img.getpixel((x, y)) for y in range(box[1], box[3]) for x in range(box[0], box[2])]
        return sum(p[0] + p[1] + p[2] for p in px) / len(px)
    k = mean(end_stone, (0, 11, 16, 16)) / max(1, mean(side, (0, 12, 16, 16)))
    side = Image.eval(side, lambda c: min(255, int(c * k)))
    side.putalpha(255)
    put(11, 8, side)

atlas.save(T)
# Mipmaps: only the changed tiles are redrawn, the rest stays hand-made.
CHANGED = [(9, 1), (10, 1), (7, 10), (10, 8), (10, 9), (11, 8)]
for path, src, size in (('data/images/terrainMipMapLevel2.png', 'tools/terrainMip2_orig_backup.png', 8),
                        ('data/images/terrainMipMapLevel3.png', 'tools/terrainMip3_orig_backup.png', 4)):
    mip = Image.open(src).convert('RGBA')
    for c, r in CHANGED:
        mip.paste(tile(c, r).resize((size, size), Image.BOX), (c * size, r * size))
    mip.save(path)
print('textures written')
