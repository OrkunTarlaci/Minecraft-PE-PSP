#include "world/level/levelgen/features.h"
#include "world/level/levelgen/Random.h"
#include "world/level/world.h"

void treeOak(World* w, Random& random, int x, int y, int z) {
    treeBasic(w, random, x, y, z, 4, LEAF_OAK, LOG_OAK);
}

// Swamp oak (Java's swamp tree): a taller trunk that may stand in a block of
// water, and a wide flat crown, two rings of radius 3 under two of radius 2.
void treeSwamp(World* w, Random& random, int x, int y, int z) {
    if (isWaterId(worldBlock(w, x, y - 1, z))) y--;   // standing in shallow water
    const unsigned char g = worldBlock(w, x, y - 1, z);
    if (g != BLOCK_GRASS && g != BLOCK_DIRT) return;
    const int h = 5 + random.nextInt(4);
    if (y < 1 || y + h + 1 >= WORLD_H) return;
    for (int k = 0; k <= h; k++) {
        const unsigned char b = worldBlock(w, x, y + k, z);
        if (b != BLOCK_AIR && b != BLOCK_LEAVES && !isWaterId(b)) return;
    }
    setBlock(w, x, y - 1, z, BLOCK_DIRT);
    for (int yy = y + h - 3; yy <= y + h; yy++) {
        const int yo = yy - (y + h);
        const int offs = 2 - yo / 2;
        for (int xx = x - offs; xx <= x + offs; xx++)
            for (int zz = z - offs; zz <= z + offs; zz++) {
                const int ax = xx > x ? xx - x : x - xx, az = zz > z ? zz - z : z - zz;
                if (ax == offs && az == offs && (random.nextInt(2) == 0 || yo == 0)) continue;
                if (worldBlock(w, xx, yy, zz) == BLOCK_AIR) setBlock(w, xx, yy, zz, BLOCK_LEAVES, LEAF_OAK);
            }
    }
    for (int k = 0; k < h; k++) setBlock(w, x, y + k, z, BLOCK_LOG, LOG_OAK);
}
