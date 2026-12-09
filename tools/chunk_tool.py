"""Inspect / edit one chunk record in an MCPSP save, raw or MPSZ-compressed.
usage: python chunk_tool.py <worlddir> <cx> <cz> [fill <id> <y0> <y1>]"""
import struct, sys, zlib, os
CH_BLOCKS = 16*16*128; CH_NIB = CH_BLOCKS//2
CH_PAYLOAD = CH_BLOCKS + CH_NIB*3 + 256
CH_RECORD = CH_PAYLOAD + 12
SECTOR = 4096

def crc32(b): return zlib.crc32(b) & 0xffffffff

wd, cx, cz = sys.argv[1], int(sys.argv[2]), int(sys.argv[3])
rx, rz = cx >> 5, cz >> 5
path = os.path.join(wd, 'chunks.dat' if (rx, rz) == (0, 0) else f'r.{rx}.{rz}.dat')
f = open(path, 'r+b'); idx = (cx & 31) + (cz & 31) * 32
f.seek(idx * 4); off, = struct.unpack('<i', f.read(4))
sec, cnt = off >> 8, off & 0xff
f.seek(sec * SECTOR); ln, = struct.unpack('<i', f.read(4)); rec = f.read(ln - 4)
compressed = rec[:4] == b'MPSZ'
raw = zlib.decompress(rec[8:], -0) if False else (zlib.decompressobj(12).decompress(rec[8:]) if compressed else rec)
if compressed: assert len(raw) == struct.unpack_from('<I', rec, 4)[0]
stored = struct.unpack_from('<I', raw, CH_PAYLOAD + 8)[0]
print(f'{path} chunk {cx},{cz}: {"MPSZ" if compressed else "raw"} {len(rec)}B -> {len(raw)}B, '
      f'magic={raw[CH_PAYLOAD:CH_PAYLOAD+4]} crc_ok={stored == crc32(raw[:CH_PAYLOAD])}')
def save_raw(raw):
    struct.pack_into('<I', raw, CH_PAYLOAD + 8, crc32(bytes(raw[:CH_PAYLOAD])))
    co = zlib.compressobj(1, zlib.DEFLATED, 12, 5); z = co.compress(bytes(raw)) + co.flush()
    new = b'MPSZ' + struct.pack('<I', len(raw)) + z
    need = (len(new) + 4) // SECTOR + 1
    assert need <= cnt, f'needs {need} sectors, slot has {cnt}'
    f.seek(sec * SECTOR); f.write(struct.pack('<i', len(new) + 4) + new); f.close()
    print('written; new record', len(new), 'B')

if len(sys.argv) > 4 and sys.argv[4] == 'portal':
    # obsidian frame 4 wide x 5 tall along x, inside lit with portal blocks (90)
    lx0, y0, lz = int(sys.argv[5]), int(sys.argv[6]), int(sys.argv[7])
    raw = bytearray(raw)
    def setb(lx, y, lz, b): raw[(lx << 11) | (lz << 7) | y] = b
    for i in range(4):
        for j in range(-1, 4):
            edge = i in (0, 3) or j in (-1, 3)
            setb(lx0 + i, y0 + j, lz, 49 if edge else 90)
            for dz in (-1, 1):
                setb(lx0 + i, y0 + j, lz + dz, 49 if j == -1 else 0)
    save_raw(raw)
    sys.exit(0)

if len(sys.argv) > 4 and sys.argv[4] == 'fill':
    bid, y0, y1 = int(sys.argv[5]), int(sys.argv[6]), int(sys.argv[7])
    raw = bytearray(raw)
    for lx in range(16):
        for lz in range(16):
            for y in range(y0, y1 + 1): raw[(lx << 11) | (lz << 7) | y] = bid
    struct.pack_into('<I', raw, CH_PAYLOAD + 8, crc32(bytes(raw[:CH_PAYLOAD])))
    co = zlib.compressobj(1, zlib.DEFLATED, 12, 5); z = co.compress(bytes(raw)) + co.flush()
    new = b'MPSZ' + struct.pack('<I', len(raw)) + z
    need = (len(new) + 4) // SECTOR + 1
    assert need <= cnt, f'needs {need} sectors, slot has {cnt}'
    f.seek(sec * SECTOR); f.write(struct.pack('<i', len(new) + 4) + new); f.close()
    print('filled; new record', len(new), 'B')
