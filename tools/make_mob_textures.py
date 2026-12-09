"""Draws the skins MCPSP adds: villagers (64x64, one per profession), the iron
golem (128x128) and the emerald item icon. Pixel art made procedurally in the
style of the game's other mobs; run from the repo root:

    python tools/make_mob_textures.py

The villager and golem skins in data/images/mob now come from
tools/import_mob_textures.py; this script writes its own procedural ones only
with --procedural, otherwise it just draws the emerald icon.
"""
import sys
PROCEDURAL = '--procedural' in sys.argv
import random
from PIL import Image

rnd = random.Random(4321)


def clamp(v):
    return max(0, min(255, int(v)))


def rgb(h):
    return ((h >> 16) & 255, (h >> 8) & 255, h & 255)


def mul(c, k):
    return tuple(clamp(v * k) for v in c)


def faces(tx, ty, w, h, d):
    """Rectangles of a box's faces in the skin (Java Edition unwrap)."""
    return {
        'top':    (tx + d,         ty,     w, d),
        'bottom': (tx + d + w,     ty,     w, d),
        'right':  (tx,             ty + d, d, h),
        'front':  (tx + d,         ty + d, w, h),
        'left':   (tx + d + w,     ty + d, d, h),
        'back':   (tx + 2 * d + w, ty + d, w, h),
    }


FACE_LIGHT = {'top': 1.12, 'bottom': 0.72, 'front': 1.0, 'back': 0.92, 'right': 0.88, 'left': 0.88}


def paint_box(img, tx, ty, w, h, d, color_fn, edge=0.86, noise=0.05):
    """color_fn(face, u, v, fw, fh) -> rgb; then face light, edge darkening, grain."""
    for name, (x0, y0, fw, fh) in faces(tx, ty, w, h, d).items():
        for v in range(fh):
            for u in range(fw):
                c = color_fn(name, u, v, fw, fh)
                if c is None:
                    continue
                k = FACE_LIGHT[name] * (1.0 + (rnd.random() * 2 - 1) * noise)
                if edge and (u == 0 or v == 0 or u == fw - 1 or v == fh - 1):
                    k *= edge
                img.putpixel((x0 + u, y0 + v), mul(c, k) + (255,))


def put(img, x, y, c):
    img.putpixel((x, y), c + (255,))


# --- villagers ----------------------------------------------------------------
SKIN = rgb(0xC08E74)
SKIN_DARK = rgb(0x9C6650)
BROW = rgb(0x3A2418)
EYE_WHITE = rgb(0xE6E6E6)
EYE_GREEN = rgb(0x2A9B3C)
NOSE = rgb(0xAE7A60)
PANTS = rgb(0x4B3226)
BOOTS = rgb(0x6C6C6C)

#             robe            apron (None = no apron)   collar
PROFESSIONS = {
    'farmer':    (rgb(0x6A4733), None,           None),
    'librarian': (rgb(0xE8E8E4), None,           None),
    'priest':    (rgb(0x8D3A74), None,           None),
    'smith':     (rgb(0x5E3F2E), rgb(0x2B2B2D),  rgb(0x2B2B2D)),
    'butcher':   (rgb(0x5E3F2E), rgb(0xE4E4E2),  None),
    'nitwit':    (rgb(0x55743A), None,           None),
}


def villager(name, robe, apron, collar):
    img = Image.new('RGBA', (64, 64), (0, 0, 0, 0))

    # head 8 x 10 x 8 at (0,0): bald, long, unibrow, green eyes
    def head(face, u, v, fw, fh):
        c = SKIN
        if face == 'top':
            return mul(SKIN, 1.05)
        if v == fh - 1:
            c = mul(SKIN, 0.85)                       # jaw line
        if face == 'front':
            if v == 4 and 1 <= u <= 6:
                return BROW
            if v == 5:
                if u in (1, 6): return EYE_WHITE
                if u in (2, 5): return EYE_GREEN
            if v == 6 and u in (1, 6): return SKIN_DARK  # cheeks
            if v == 8 and 2 <= u <= 5: return mul(SKIN_DARK, 0.85)  # mouth
        return c
    paint_box(img, 0, 0, 8, 10, 8, head, edge=0.9)

    # nose 2 x 4 x 2 at (24,0)
    def nose(face, u, v, fw, fh):
        if face == 'front' and v == fh - 1:
            return mul(NOSE, 0.75)
        return NOSE
    paint_box(img, 24, 0, 2, 4, 2, nose, edge=0.92)

    # body 8 x 12 x 6 at (16,20), hidden under the robe: shirt in robe colour
    paint_box(img, 16, 20, 8, 12, 6, lambda f, u, v, fw, fh: mul(robe, 0.9))

    # robe 8 x 18 x 6 at (0,38)
    def robe_fn(face, u, v, fw, fh):
        c = robe
        if v >= fh - 2 and face != 'top':
            c = mul(robe, 0.78)                       # hem
        if face == 'front':
            if collar and v <= 2 and 1 <= u <= 6:
                return collar
            if apron and 3 <= v <= 15 and 1 <= u <= 6:
                return mul(apron, 0.92 if u in (1, 6) else 1.0)
            if u in (3, 4) and 2 <= v < fh - 2:
                c = mul(c, 0.9)                       # centre seam
        if face == 'back' and u in (3, 4):
            c = mul(c, 0.92)
        return c
    paint_box(img, 0, 38, 8, 18, 6, robe_fn)

    # hands 4 x 8 x 4 at (44,22) and the crossed forearms 8 x 4 x 4 at (40,38)
    def sleeve(face, u, v, fw, fh):
        if face == 'bottom':
            return SKIN                               # palms under the cuffs
        return robe
    paint_box(img, 44, 22, 4, 8, 4, sleeve)
    paint_box(img, 40, 38, 8, 4, 4, lambda f, u, v, fw, fh: robe)

    # legs 4 x 12 x 4 at (0,22): trousers and grey shoes
    def leg(face, u, v, fw, fh):
        if face == 'bottom':
            return mul(BOOTS, 0.8)
        if face != 'top' and v >= fh - 3:
            return BOOTS if v > fh - 3 else mul(BOOTS, 1.15)
        return PANTS
    paint_box(img, 0, 22, 4, 12, 4, leg)
    if PROCEDURAL:
        img.save(f'data/images/mob/villager_{name}.png')


for n, (r, a, c) in PROFESSIONS.items():
    villager(n, r, a, c)

# --- iron golem ---------------------------------------------------------------
IRON = rgb(0xEAE2D8)
IRON_DARK = rgb(0xBBA99B)
IRON_PALE = rgb(0xF6F2EC)
VINE = rgb(0x5A8C30)
VINE_DARK = rgb(0x3D6A22)
FLOWER = rgb(0xE6C43A)
FOOT = rgb(0x6B5040)
EYE_RED = rgb(0x8E1C1C)

g = Image.new('RGBA', (128, 128), (0, 0, 0, 0))


def blotchy(u, v, seed):
    # soft lighter / darker patches, like hammered metal plates
    h = (u * 73856093 ^ v * 19349663 ^ seed * 83492791) & 0xFFFF
    if h % 23 == 0: return IRON_PALE
    if h % 29 == 0: return mul(IRON, 0.95)
    return IRON


def golem_box(tx, ty, w, h, d, seed, extra=None):
    def fn(face, u, v, fw, fh):
        if extra:
            c = extra(face, u, v, fw, fh)
            if c is not None:
                return c
        if face == 'top':
            return IRON_PALE
        c = blotchy(u, v, seed)
        if (u == 0 or u == fw - 1) and face in ('front', 'back'):
            c = IRON_DARK                             # dark plate seams at the corners
        return c
    paint_box(g, tx, ty, w, h, d, fn, edge=0.9, noise=0.025)


def vines(tx, ty, w, h, d, n, length):
    """Vines growing down the sides of a box, with yellow flowers."""
    W = 2 * d + 2 * w
    for _ in range(n):
        x = tx + rnd.randrange(W)
        y = ty + d + rnd.randrange(max(1, h // 3))
        for k in range(rnd.randrange(length // 2, length)):
            yy = y + k
            if yy >= ty + d + h:
                break
            put(g, x, yy, VINE if rnd.random() < 0.7 else VINE_DARK)
            if rnd.random() < 0.3:                   # leaves
                xx = x + rnd.choice((-1, 1))
                if tx <= xx < tx + W:
                    put(g, xx, yy, VINE)
            if rnd.random() < 0.08:
                put(g, x, yy, FLOWER)
            if rnd.random() < 0.15:
                x = max(tx, min(tx + W - 1, x + rnd.choice((-1, 1))))


# head 8 x 10 x 8 at (0,0): heavy brow, red eyes, grooves on the forehead
def golem_head(face, u, v, fw, fh):
    if face == 'front':
        if v in (1, 2) and u in (3, 4):
            return mul(IRON, 0.8)                     # forehead grooves
        if v == 4 and 1 <= u <= 6:
            return IRON_DARK
        if v == 5 and u in (2, 5):
            return EYE_RED
        if v == 5 and u in (1, 6):
            return mul(IRON_DARK, 0.8)
        if v >= 8 and 2 <= u <= 5:
            return mul(IRON, 0.9)                     # mouth plate
    if face == 'top' and u in (3, 4) and 2 <= v <= 5:
        return mul(IRON, 0.85)
    return None
golem_box(0, 0, 8, 10, 8, 1, golem_head)
golem_box(24, 0, 2, 4, 2, 2, lambda f, u, v, fw, fh: mul(IRON, 0.9) if f != 'top' else None)

# body 18 x 12 x 11 at (0,40), waist 9 x 5 x 6 at (0,70)
golem_box(0, 40, 18, 12, 11, 3)
vines(0, 40, 18, 12, 11, 14, 12)
golem_box(0, 70, 9, 5, 6, 4)
vines(0, 70, 9, 5, 6, 4, 5)


# arms 4 x 30 x 6 at (60,21) and (60,58): dark hands at the bottom
def arm_extra(face, u, v, fw, fh):
    if face == 'bottom':
        return FOOT
    if face != 'top' and v >= fh - 3:
        return mul(FOOT, 1.1 if v == fh - 3 else 1.0)
    return None
golem_box(60, 21, 4, 30, 6, 5, arm_extra)
vines(60, 21, 4, 30, 6, 6, 18)
golem_box(60, 58, 4, 30, 6, 6, arm_extra)
vines(60, 58, 4, 30, 6, 6, 18)


# legs 6 x 16 x 5 at (37,0) and (60,0): dark feet
def leg_extra(face, u, v, fw, fh):
    if face == 'bottom':
        return FOOT
    if face != 'top' and v >= fh - 2:
        return FOOT
    return None
golem_box(37, 0, 6, 16, 5, 7, leg_extra)
vines(37, 0, 6, 16, 5, 3, 8)
golem_box(60, 0, 6, 16, 5, 8, leg_extra)
vines(60, 0, 6, 16, 5, 3, 8)
if PROCEDURAL:
    g.save('data/images/mob/iron_golem.png')

# --- emerald icon: items.png (8,10) and gui_blocks flat icon 20 -----------------
em = Image.new('RGBA', (16, 16), (0, 0, 0, 0))
shape = [
    '................',
    '................',
    '......XXXX......',
    '.....XLLLLX.....',
    '....XLLHLLLX....',
    '...XLLHLLLMMX...',
    '...XLHLLLMMMX...',
    '...XLLLLMMMDX...',
    '...XLLLMMMDDX...',
    '...XLLMMMDDDX...',
    '....XMMMDDDX....',
    '.....XMDDDX.....',
    '......XXXX......',
    '................',
    '................',
    '................',
]
pal = {'X': (12, 70, 40), 'L': (90, 230, 140), 'H': (220, 255, 230), 'M': (40, 190, 100), 'D': (20, 130, 70)}
for y, row in enumerate(shape):
    for x, ch in enumerate(row):
        if ch in pal:
            em.putpixel((x, y), pal[ch] + (255,))
items = Image.open('tools/items_orig_backup.png').convert('RGBA')
items.save('data/images/gui/items.png')
gui = Image.open('tools/gui_blocks_orig_backup.png').convert('RGBA')
# flat GUI icons for the new items, copied from their items.png cells
for (c, r), i in (((10, 11), 20), ((11, 6), 21), ((12, 6), 22), ((13, 9), 23), ((11, 9), 24), ((14, 2), 25),
                   ((8, 6), 26), ((9, 5), 27), ((10, 5), 28), ((13, 10), 29), ((11, 8), 30), ((12, 8), 31), ((12, 9), 93), ((13, 11), 94)):
    cell = items.crop((c * 16, r * 16, c * 16 + 16, r * 16 + 16))
    gui.paste(cell, ((i & 31) * 16, (27 + (i >> 5)) * 16))
gui.save('data/images/gui/gui_blocks.png')

# preview sheet (not shipped): every skin scaled up, for checking by eye
prev = Image.new("RGBA", (64 * 6 * 4, 64 * 4 + 128 * 4), (40, 40, 40, 255))
for i, n in enumerate(PROFESSIONS):
    prev.paste(Image.open(f'data/images/mob/villager_{n}.png').resize((256, 256), Image.NEAREST), (i * 256, 0))
prev.paste(g.resize((512, 512), Image.NEAREST), (0, 256))
prev.save('tools/mob_textures_preview.png')
print('mob textures written')
