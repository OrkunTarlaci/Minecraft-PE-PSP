"""Flat inventory icons for the newer items.

    python tools/add_item_icons.py

The inventory draws items >= 256 from the flat-icon cells of
data/images/gui/gui_blocks.png (cell i sits at x = (i & 31) * 16,
y = (27 + (i >> 5)) * 16) through kItemIcon[id - 256] in src/gpu/item_icons.h.
This copies each item's sprite from gui/items.png into a free cell and points
the table at it. Safe to run again.
"""
import os, re
from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
GUI = os.path.join(ROOT, 'data', 'images', 'gui', 'gui_blocks.png')
ITEMS = os.path.join(ROOT, 'data', 'images', 'gui', 'items.png')
HDR = os.path.join(ROOT, 'src', 'gpu', 'item_icons.h')

# item id: (items.png column, row, gui cell)
NEW = {
    329: (8, 6, 26),    # saddle
    349: (9, 5, 27),    # raw fish
    350: (10, 5, 28),   # cooked fish
    378: (13, 10, 29),  # magma cream
    375: (11, 8, 30),   # spider eye
    374: (12, 8, 31),   # glass bottle
    380: (12, 9, 93),   # cauldron
    390: (13, 11, 94),  # flower pot
    341: (14, 1, 166),  # slimeball
    330: (12, 2, 167),  # iron door
}

# Sprites taken straight from the classic (Java 1.8.9) item textures kept in
# tools/icons: item id (or None for a fixed cell): (png, gui cell, items.png cell).
# Cells 160+ sit in the free block right of the block icons (FLAT_ICON_X/Y).
PNG = {
    460: ('fish_salmon_raw.png', 160, (1, 9)),
    463: ('fish_salmon_cooked.png', 161, (0, 10)),
    461: ('fish_clownfish_raw.png', 162, (1, 10)),
    462: ('fish_pufferfish_raw.png', 163, (2, 10)),
    423: ('mutton_raw.png', 164, (3, 10)),
    424: ('mutton_cooked.png', 165, (4, 10)),
    -146: ('bucket_lava.png', 146, None),     # the old-style lava bucket
}


def cell_xy(cell):
    if cell < 160:
        return (cell & 31) * 16, (27 + (cell >> 5)) * 16
    k = cell - 160
    return (20 + k % 12) * 16, (k // 12) * 16


def main():
    gui = Image.open(GUI).convert('RGBA')
    items = Image.open(ITEMS).convert('RGBA')
    for iid, (c, r, cell) in NEW.items():
        spr = items.crop((c * 16, r * 16, c * 16 + 16, r * 16 + 16))
        x, y = cell_xy(cell)
        gui.paste(Image.new('RGBA', (16, 16), (0, 0, 0, 0)), (x, y))
        gui.paste(spr, (x, y))
    for iid, (png, cell, icell) in PNG.items():
        spr = Image.open(os.path.join(ROOT, 'tools', 'icons', png)).convert('RGBA')
        x, y = cell_xy(cell)
        gui.paste(Image.new('RGBA', (16, 16), (0, 0, 0, 0)), (x, y))
        gui.paste(spr, (x, y))
        if icell:
            items.paste(Image.new('RGBA', (16, 16), (0, 0, 0, 0)), (icell[0] * 16, icell[1] * 16))
            items.paste(spr, (icell[0] * 16, icell[1] * 16))
    gui.save(GUI)
    items.save(ITEMS)

    src = open(HDR, encoding='utf-8').read()
    m = re.search(r'static const short kItemIcon\[256\] = \{(.*?)\};', src, re.S)
    vals = [int(v) for v in re.findall(r'-?\d+', m.group(1))]
    assert len(vals) == 256
    for iid, (_, _, cell) in NEW.items():
        vals[iid - 256] = cell
    for iid, (_, cell, _) in PNG.items():
        if iid > 0:
            vals[iid - 256] = cell
    rows = []
    for i in range(0, 256, 8):
        rows.append('    ' + ' '.join('%5d,' % v for v in vals[i:i + 8]))
    body = '\n' + '\n'.join(rows) + '\n'
    src = src[:m.start(1)] + body + src[m.end(1):]
    open(HDR, 'w', encoding='utf-8', newline='').write(src)
    print('item icons added:', sorted(NEW))


if __name__ == '__main__':
    main()
