// Terrain for the Nether and the End.
//
// Nether: one big cave system between a bedrock floor and a bedrock roof, a
// lava sea at y 31, soul sand and gravel shores, glowstone hanging from the
// roof, quartz ore, lava falls, fire and mushrooms.
//
// End: one end stone island around 0,0 floating over the void, with obsidian
// pillars in a ring. The dragon lives there (see ender_dragon.cpp).

#include "world/level/levelgen/nether_fortress.h"
#include "world/level/levelgen/mcpegen.h"
#include "world/level/levelgen/mcpegen_internal.h"
#include "world/level/levelgen/features.h"
#include "world/level/world.h"
#include "world/level/chunk/chunk.h"

#include <math.h>
#include <string.h>

static const int NETHER_LAVA_Y = 31;

// --- Nether -----------------------------------------------------------------

void McpeGen::netherChunk(World* w, int chunkX, int chunkZ) {
    // Density on a 5 x 17 x 5 grid (4 x 8 x 4 blocks a cell), interpolated.
    const int xs = 5, ys = 17, zs = 5;
    const float s = 684.412f;
    const int x0 = chunkX * 4, z0 = chunkZ * 4;

    pnr = perlinNoise1.getRegion(pnr, (float)x0, 0.0f, (float)z0, xs, ys, zs, s / 80.0f, s * 3 / 60.0f, s / 80.0f);
    ar  = lperlinNoise1.getRegion(ar,  (float)x0, 0.0f, (float)z0, xs, ys, zs, s, s * 3, s);
    br  = lperlinNoise2.getRegion(br,  (float)x0, 0.0f, (float)z0, xs, ys, zs, s, s * 3, s);

    float yoffs[17];
    for (int yy = 0; yy < ys; yy++) {
        float o = cosf(yy * 3.14159265f * 6.0f / (float)ys) * 2.0f;
        float d = (float)yy;
        if (yy > ys / 2) d = (float)(ys - 1 - yy);
        if (d < 4.0f) { d = 4.0f - d; o -= d * d * d * 10.0f; }
        yoffs[yy] = o;
    }
    int p = 0;
    for (int xx = 0; xx < xs; xx++)
        for (int zz = 0; zz < zs; zz++)
            for (int yy = 0; yy < ys; yy++) {
                const float bb = ar[p] / 512.0f, cc = br[p] / 512.0f;
                const float v = (pnr[p] / 10.0f + 1.0f) / 2.0f;
                float val = v < 0 ? bb : v > 1 ? cc : bb + (cc - bb) * v;
                val -= yoffs[yy];
                if (yy > ys - 4) {
                    const float slide = (yy - (ys - 4)) / 3.0f;
                    val = val * (1 - slide) + -10.0f * slide;
                }
                buffer[p++] = val;
            }

    unsigned char col[WORLD_H];
    for (int lx = 0; lx < 16; lx++)
        for (int lz = 0; lz < 16; lz++) {
            const int xc = lx >> 2, zc = lz >> 2;
            const float fx = (lx & 3) / 4.0f, fz = (lz & 3) / 4.0f;
            for (int y = 0; y < WORLD_H; y++) {
                const int yc = y >> 3;
                const float fy = (y & 7) / 8.0f;
                #define D(X, Z, Y) buffer[((xc + (X)) * zs + (zc + (Z))) * ys + (yc + (Y))]
                const float c00 = D(0, 0, 0) + (D(0, 0, 1) - D(0, 0, 0)) * fy;
                const float c01 = D(0, 1, 0) + (D(0, 1, 1) - D(0, 1, 0)) * fy;
                const float c10 = D(1, 0, 0) + (D(1, 0, 1) - D(1, 0, 0)) * fy;
                const float c11 = D(1, 1, 0) + (D(1, 1, 1) - D(1, 1, 0)) * fy;
                #undef D
                const float c0 = c00 + (c10 - c00) * fx, c1 = c01 + (c11 - c01) * fx;
                const float val = c0 + (c1 - c0) * fz;
                col[y] = val > 0 ? BLOCK_NETHERRACK : (y <= NETHER_LAVA_Y ? BLOCK_CALM_LAVA : BLOCK_AIR);
            }

            // bedrock floor and roof, ragged
            const int gx = chunkX * 16 + lx, gz = chunkZ * 16 + lz;
            for (int y = 0; y < 5; y++) {
                if (y <= (int)random.nextInt(5)) col[y] = BLOCK_BEDROCK;
                if (WORLD_H - 1 - y >= WORLD_H - 1 - (int)random.nextInt(5)) col[WORLD_H - 1 - y] = BLOCK_BEDROCK;
            }
            col[0] = BLOCK_BEDROCK; col[WORLD_H - 1] = BLOCK_BEDROCK;

            // soul sand and gravel shores around the lava sea
            const float sn = perlinNoise2.getValue(gx / 16.0f, gz / 16.0f);
            const float gn = perlinNoise3.getValue(gx / 16.0f + 109.0f, gz / 16.0f);
            for (int y = NETHER_LAVA_Y - 3; y <= NETHER_LAVA_Y + 4; y++) {
                if (col[y] != BLOCK_NETHERRACK || col[y + 1] == BLOCK_NETHERRACK) continue;
                if (sn > 0.6f)      { col[y] = BLOCK_SOUL_SAND; if (y > 0 && col[y - 1] == BLOCK_NETHERRACK) col[y - 1] = BLOCK_SOUL_SAND; }
                else if (gn > 1.2f) col[y] = BLOCK_GRAVEL;
            }
            fortressColumn(worldGenSeed(), gx, gz, col);
            blockColumnPut(w, gx, gz, col);
        }
}

static void netherGlowstone(World* w, Random& r, int x, int y, int z) {
    if (worldBlock(w, x, y, z) != BLOCK_AIR) return;
    if (worldBlock(w, x, y + 1, z) != BLOCK_NETHERRACK) return;
    setBlock(w, x, y, z, BLOCK_GLOWSTONE);
    for (int i = 0; i < 400; i++) {
        const int xx = x + r.nextInt(8) - r.nextInt(8);
        const int yy = y - r.nextInt(12);
        const int zz = z + r.nextInt(8) - r.nextInt(8);
        if (worldBlock(w, xx, yy, zz) != BLOCK_AIR) continue;
        int n = 0;
        for (int f = 0; f < 6; f++)
            if (worldBlock(w, xx + kFaceNeighbor[f][0], yy + kFaceNeighbor[f][1], zz + kFaceNeighbor[f][2]) == BLOCK_GLOWSTONE) n++;
        if (n == 1) setBlock(w, xx, yy, zz, BLOCK_GLOWSTONE);
    }
}

static void netherVein(World* w, Random& r, int x, int y, int z, unsigned char id, int size) {
    for (int i = 0; i < size; i++) {
        if (worldBlock(w, x, y, z) == BLOCK_NETHERRACK) setBlock(w, x, y, z, id);
        x += r.nextInt(3) - 1; y += r.nextInt(3) - 1; z += r.nextInt(3) - 1;
    }
}

bool McpeGen::netherPost(World* w, int chunkX, int chunkZ, int phase) {
    (void)phase;
    const int xo = chunkX * 16 + 8, zo = chunkZ * 16 + 8;
    random.setSeed((long)(int)((unsigned int)chunkX * 341873128u ^ (unsigned int)chunkZ * 132897987u ^ (unsigned int)worldSeed));

    // lava falls out of the walls
    for (int i = 0; i < 8; i++) {
        const int x = xo + random.nextInt(16), y = random.nextInt(120) + 4, z = zo + random.nextInt(16);
        if (worldBlock(w, x, y, z) != BLOCK_NETHERRACK || worldBlock(w, x, y + 1, z) != BLOCK_NETHERRACK) continue;
        int open = 0;
        for (int f = 0; f < 6; f++)
            if (f != 3 && worldBlock(w, x + kFaceNeighbor[f][0], y + kFaceNeighbor[f][1], z + kFaceNeighbor[f][2]) == BLOCK_AIR) open++;
        if (open == 1) springFeature(w, x, y, z, BLOCK_LAVA);
    }
    // fire on the ground
    const int fires = random.nextInt(random.nextInt(10) + 1) + 1;
    for (int i = 0; i < fires; i++) {
        const int x = xo + random.nextInt(16), y = random.nextInt(120) + 4, z = zo + random.nextInt(16);
        for (int k = 0; k < 16; k++) {
            const int fx = x + random.nextInt(8) - random.nextInt(8), fz = z + random.nextInt(8) - random.nextInt(8);
            const int fy = y + random.nextInt(4) - random.nextInt(4);
            if (worldBlock(w, fx, fy, fz) == BLOCK_AIR && worldBlock(w, fx, fy - 1, fz) == BLOCK_NETHERRACK)
                setBlock(w, fx, fy, fz, BLOCK_FIRE);
        }
    }
    // glowstone hanging from the roof
    const int glow = random.nextInt(random.nextInt(10) + 1);
    for (int i = 0; i < glow + 1; i++)
        netherGlowstone(w, random, xo + random.nextInt(16), random.nextInt(120) + 4, zo + random.nextInt(16));
    for (int i = 0; i < 4; i++)
        netherGlowstone(w, random, xo + random.nextInt(16), random.nextInt(128), zo + random.nextInt(16));
    // mushrooms
    if (random.nextInt(2) == 0) mushroomFeature(w, random, xo + random.nextInt(16), random.nextInt(128), zo + random.nextInt(16), BLOCK_MUSHROOM_BROWN);
    if (random.nextInt(2) == 0) mushroomFeature(w, random, xo + random.nextInt(16), random.nextInt(128), zo + random.nextInt(16), BLOCK_MUSHROOM_RED);
    // quartz
    for (int i = 0; i < 14; i++)
        netherVein(w, random, xo + random.nextInt(16), 10 + random.nextInt(108), zo + random.nextInt(16), BLOCK_QUARTZ_ORE, 10);
    return true;
}

// --- End --------------------------------------------------------------------

static const int END_PILLARS = 10;

// The first pillars of this port (tall square-ish columns), kept so worlds
// that already have them can be rebuilt with the new ones.
void endPillarOld(long seed, int i, int* x, int* z, int* radius, int* height) {
    const float a = 2.0f * 3.14159265f * i / END_PILLARS;
    *x = (int)floorf(42.0f * cosf(a));
    *z = (int)floorf(42.0f * sinf(a));
    unsigned int h = (unsigned int)seed * 2654435761u ^ (unsigned int)(i * 40503);
    h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15;
    *radius = 2 + (int)(h % 3u);
    *height = 76 + (int)((h >> 8) % 28u);
}

// Ten round obsidian pillars on a ring of radius 42, as in today's game: each
// gets its own size step (0..9, shuffled by the seed); the higher the step the
// taller and wider. Tops between y 68 and 86 (8 to 26 blocks above the island).
void endPillar(long seed, int i, int* x, int* z, int* radius, int* height) {
    const float a = 2.0f * 3.14159265f * i / END_PILLARS;
    *x = (int)floorf(42.0f * cosf(a));
    *z = (int)floorf(42.0f * sinf(a));
    unsigned int h = (unsigned int)seed * 2654435761u;
    h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15;
    const int step = (int)((i * 7u + h) % (unsigned)END_PILLARS);   // 7 and 10 coprime: a shuffle
    *radius = 2 + step / 3;
    *height = 68 + step * 2;
}

// Inside pillar i's round footprint?
bool endPillarCovers(int dx, int dz, int r) { return dx * dx + dz * dz <= r * r + r; }

void McpeGen::endChunk(World* w, int chunkX, int chunkZ) {
    unsigned char col[WORLD_H];
    for (int lx = 0; lx < 16; lx++)
        for (int lz = 0; lz < 16; lz++) {
            const int gx = chunkX * 16 + lx, gz = chunkZ * 16 + lz;
            memset(col, BLOCK_AIR, sizeof(col));
            const float d = sqrtf((float)(gx * gx + gz * gz));
            const float edge = 88.0f + perlinNoise2.getValue(gx / 24.0f, gz / 24.0f) * 6.0f;
            if (d < edge) {
                const float t = 1.0f - (d / edge) * (d / edge);
                const int top = 56 + (int)(perlinNoise3.getValue(gx / 18.0f, gz / 18.0f) * 2.0f + t * 4.0f);
                const int bottom = top - (int)(t * 44.0f) - 2;
                for (int y = bottom < 1 ? 1 : bottom; y <= top && y < WORLD_H; y++) col[y] = BLOCK_END_STONE;
            }
            for (int i = 0; i < END_PILLARS; i++) {
                int px, pz, r, h;
                endPillar(worldSeed, i, &px, &pz, &r, &h);
                const int dx = gx - px, dz = gz - pz;
                if (!endPillarCovers(dx, dz, r)) continue;
                for (int y = 40; y < h && y < WORLD_H; y++) col[y] = BLOCK_OBSIDIAN;
                if (dx == 0 && dz == 0 && h + 1 < WORLD_H) {
                    col[h] = BLOCK_BEDROCK;           // the crystal sits here
                    col[h + 1] = BLOCK_FIRE;
                }
            }
            blockColumnPut(w, gx, gz, col);
        }
}
