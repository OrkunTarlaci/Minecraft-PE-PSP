"""Move the player in an MCPSP level.dat (little-endian MCPE NBT) for testing.
usage: python teleport.py <level.dat> <x> <y> <z>"""
import struct, sys
path, x, y, z = sys.argv[1], *map(float, sys.argv[2:5])
d = bytearray(open(path, 'rb').read())
needle = b'\x09\x03\x00Pos\x05\x03\x00\x00\x00'   # TAG_List "Pos" of 3 floats
i = d.find(needle)
if i < 0: sys.exit('Pos not found')
o = i + len(needle)
print('old', struct.unpack_from('<3f', d, o))
struct.pack_into('<3f', d, o, x, y, z)
open(path, 'wb').write(d)
print('new', struct.unpack_from('<3f', d, o))
