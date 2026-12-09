"""Copies the villager and iron golem skins from the folder the user supplied
into data/images/mob, converted to RGBA (the PSP loader wants truecolour).
The golem file is a 120 px thumbnail of the 128 px skin, so it is scaled back.

    python tools/import_mob_textures.py "C:/Users/MSI/Desktop/minecraft dokular"
"""
import sys, os
from PIL import Image

src = sys.argv[1]
names = {
    'Farmer_(texture)_JE1.png':     'villager_farmer.png',
    'Librarian_(texture)_JE1.png':  'villager_librarian.png',
    'Priest_(texture)_JE1.png':     'villager_priest.png',
    'Blacksmith_(texture)_JE1.png': 'villager_smith.png',
    'Butcher_(texture)_JE1.png':    'villager_butcher.png',
    'Nitwit_(texture)_JE1.png':     'villager_nitwit.png',
}
for a, b in names.items():
    im = Image.open(os.path.join(src, a)).convert('RGBA')
    assert im.size == (64, 64), (a, im.size)
    im.save(os.path.join('data/images/mob', b))
g = Image.open(os.path.join(src, '120px-Iron_Golem_(texture).png')).convert('RGBA')
if g.size != (128, 128):
    g = g.resize((128, 128), Image.NEAREST)
# the thumbnail has soft alpha at the edges; the PSP alpha-tests, so make it hard
px = g.load()
for y in range(128):
    for x in range(128):
        r, gg, b, a = px[x, y]
        px[x, y] = (r, gg, b, 255 if a >= 128 else 0)
g.save('data/images/mob/iron_golem.png')
print('imported')

# Nether / End mobs (the user put them in sibling folders of `src`)
desk = os.path.dirname(os.path.abspath(src))
extra = {
    os.path.join(desk, 'Nether', 'Blaze_(texture).png'):              ('blaze.png', (64, 32)),
    os.path.join(src, 'Enderman_(texture).webp'):                      ('enderman.png', (64, 32)),
    os.path.join(desk, 'End', 'Enderman_(eyes_texture)_JE2.png'):     ('enderman_eyes.png', (64, 32)),
    os.path.join(src, 'Pale_Wolf_(texture).webp'):                     ('wolf.png', (64, 32)),
}
for a, (b, size) in extra.items():
    im = Image.open(a).convert('RGBA')
    assert im.size == size, (a, im.size)
    im.save(os.path.join('data/images/mob', b))
print('imported nether/end mobs')

# tame wolf collar: a red band round the front of the mane (box 21,0 8x6x7),
# drawn over the mane slightly inflated
col = Image.new('RGBA', (64, 32), (0, 0, 0, 0))
for u in range(21, 51):
    for v in (7, 8):
        shade = (190, 30, 30, 255) if v == 7 else (150, 20, 20, 255)
        col.putpixel((u, v), shade)
col.save('data/images/mob/wolf_collar.png')
print('wolf collar written')
