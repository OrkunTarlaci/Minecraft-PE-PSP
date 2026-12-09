"""Copies the newer mob textures from the reference folder into data/images/mob.

    python tools/import_new_mobs.py

The reference folder ("Minecraft tüm herşey" next to the source tree) holds
wiki downloads: some are scaled (120px-...), so they are brought back to the
size the models expect with nearest-neighbour sampling, and their soft edges
made hard (the PSP alpha-tests). The snow golem has no usable skin there, so
it is painted from the snow and pumpkin tiles of terrain.png.
"""
import os
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
REF = os.path.join(ROOT, '..', 'Minecraft tüm herşey')
OUT = os.path.join(ROOT, 'data', 'images', 'mob')

# (source, destination, size, keep soft alpha)
COPIES = [
    ('minecraft main/Slime_(texture).webp', 'slime.png', (64, 32), True),
    ('Nether/Magmacube_(texture).webp', 'magmacube.png', (64, 64), False),
    ('Nether/Wither_Skeleton_(texture).webp', 'wither_skeleton.png', (64, 32), False),
    ('minecraft main/Zombie_Villager_(texture).webp', 'zombie_villager.png', (64, 64), False),
    ('minecraft main/60px-Witch_(texture).webp', 'witch.png', (64, 128), False),
    ('minecraft main/120px-Silverfish_(texture).webp', 'silverfish.png', (64, 32), False),
    ('minecraft main/Ocelot_(texture).webp', 'ocelot.png', (64, 32), False),
    ('minecraft main/All_Black_Cat_(texture).webp', 'cat_black.png', (64, 32), False),
    ('minecraft main/Squid_(texture).webp', 'squid.png', (64, 32), False),
    ('minecraft main/Cod_(texture).webp', 'cod.png', (32, 32), False),
    ('minecraft main/Salmon_(texture).png', 'salmon.png', (32, 32), False),
    ('minecraft main/Pufferfish_(texture).webp', 'pufferfish.png', (32, 32), False),
    ('minecraft main/Dolphin_(texture).webp', 'dolphin.png', (64, 64), False),
]
HORSES = ['white', 'creamy', 'chestnut', 'brown', 'black', 'gray', 'darkbrown']


def put(src, dst, size, soft=False):
    im = Image.open(os.path.join(REF, src)).convert('RGBA')
    if im.size != size:
        im = im.resize(size, Image.NEAREST)
    if not soft:
        px = im.load()
        for y in range(size[1]):
            for x in range(size[0]):
                r, g, b, a = px[x, y]
                px[x, y] = (r, g, b, 255 if a >= 128 else 0)
    im.save(os.path.join(OUT, dst))
    print(dst, im.size)


def tile(terrain, col, row):
    t = terrain.size[0] // 16
    return terrain.crop((col * t, row * t, col * t + t, row * t + t))


def paint_box(img, tx, ty, w, h, d, faces):
    """faces: dict face name -> image (scaled to fit); 'all' fills the rest."""
    rects = {
        'top':    (tx + d, ty, w, d),
        'bottom': (tx + d + w, ty, w, d),
        'right':  (tx, ty + d, d, h),
        'front':  (tx + d, ty + d, w, h),
        'left':   (tx + d + w, ty + d, d, h),
        'back':   (tx + d + w + d, ty + d, w, h),
    }
    for name, (x, y, fw, fh) in rects.items():
        src = faces.get(name, faces['all'])
        img.paste(src.resize((fw, fh), Image.NEAREST), (x, y))


def snow_golem():
    terrain = Image.open(os.path.join(ROOT, 'data', 'images', 'terrain.png')).convert('RGBA')
    snow = tile(terrain, 2, 4)
    img = Image.new('RGBA', (64, 64), (0, 0, 0, 0))
    top = tile(terrain, 6, 6)
    paint_box(img, 0, 0, 8, 8, 8, {'all': tile(terrain, 6, 7), 'top': top, 'bottom': top,
                                   'front': tile(terrain, 7, 7)})
    paint_box(img, 0, 16, 10, 10, 10, {'all': snow})
    paint_box(img, 0, 36, 12, 12, 12, {'all': snow})
    stick = Image.new('RGBA', (12, 2), (104, 78, 47, 255))
    for x in range(0, 12, 3):
        stick.putpixel((x, 0), (79, 57, 33, 255))
    paint_box(img, 32, 0, 12, 2, 2, {'all': stick})
    img.save(os.path.join(OUT, 'snow_golem.png'))
    print('snow_golem.png', img.size)


def main():
    for src, dst, size, soft in COPIES:
        put(src, dst, size, soft)
    for h in HORSES:
        put('horse/horse_%s.png' % h, 'horse_%s.png' % h, (64, 64))
    put('horse/horse_markings_white.png', 'horse_markings_white.png', (64, 64))
    put('horse/horse_markings_blackdots.png', 'horse_markings_blackdots.png', (64, 64))
    put('horse/donkey.png', 'donkey.png', (64, 64))
    put('horse/mule.png', 'mule.png', (64, 64))
    snow_golem()


if __name__ == '__main__':
    main()


def bake_markings():
    """Horse coats with the white and black-dot markings painted in (one
    texture each, so the model is drawn once)."""
    for h in HORSES:
        base = Image.open(os.path.join(OUT, 'horse_%s.png' % h)).convert('RGBA')
        for mark, suffix in (('white', '_white'), ('blackdots', '_dots')):
            m = Image.open(os.path.join(OUT, 'horse_markings_%s.png' % mark)).convert('RGBA')
            out = base.copy()
            out.alpha_composite(m)
            out.save(os.path.join(OUT, 'horse_%s%s.png' % (h, suffix)))
    for mark in ('white', 'blackdots'):
        os.remove(os.path.join(OUT, 'horse_markings_%s.png' % mark))
    print('horse markings baked')


if __name__ == '__main__':
    bake_markings()
