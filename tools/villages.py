"""List village candidate centres (same hash as feature_village.cpp). The biome
check happens in-game, so roughly the open-land ones become real villages.
usage: python villages.py <level.dat> <blockX> <blockZ> [radiusRegions]"""
import struct, sys
M = 0xFFFFFFFF
def vhash(seed, a, b, salt):
    h = (seed * 0x9E3779B1) & M
    h ^= (a * 0x85EBCA77) & M; h ^= (b * 0xC2B2AE3D) & M; h ^= (salt * 0x27D4EB2F) & M
    h ^= h >> 15; h = (h * 0x2C1B3C6D) & M
    h ^= h >> 12; h = (h * 0x297A2D39) & M
    h ^= h >> 15
    return h
d = open(sys.argv[1], 'rb').read()
i = d.find(b'\x0a\x00RandomSeed') ; i = d.find(b'RandomSeed')
seed = struct.unpack_from('<i', d, i + 10)[0] & M   # TAG_Int payload follows the name
REGION = 19
bx, bz = int(sys.argv[2]), int(sys.argv[3]); rr = int(sys.argv[4]) if len(sys.argv) > 4 else 2
crx, crz = (bx >> 4) // REGION, (bz >> 4) // REGION
print('seed', seed if seed < 2**31 else seed - 2**32)
for rz in range(crz - rr, crz + rr + 1):
    for rx in range(crx - rr, crx + rr + 1):
        h = vhash(seed, rx & M, rz & M, 0x56494C4C)
        if h % 100 >= 75: continue
        r = 2 + ((h >> 8) & 1)
        vcx = rx * REGION + 4 + (h >> 12) % (REGION - 8)
        vcz = rz * REGION + 4 + (h >> 20) % (REGION - 8)
        print(f'region {rx},{rz}: centre cell {vcx},{vcz} r={r} -> well at x={vcx*16+16} z={vcz*16+16}')
