#include "world/level/levelgen/nether_fortress.h"
#include "world/level/levelgen/mcpegen.h"
#include "world/level/world.h"
#include "world/level/level.h"
#include "world/level/dimension.h"
#include "world/level/chunk/chunk.h"
#include "world/entity/mob.h"
#include "world/entity/mob_factory.h"
#include "world/entity/entity_types.h"
#include "world/entity/local_player.h"
#include <math.h>
#include <stdlib.h>

extern Level g_level;
extern World g_world;

static unsigned int mix(long seed, int a, int b) {
    unsigned int h = (unsigned int)seed ^ 0x5F3A1C27u;
    h ^= (unsigned int)a * 0x9E3779B1u; h = (h << 13) | (h >> 19);
    h ^= (unsigned int)b * 0x85EBCA77u; h *= 0xC2B2AE3Du;
    h ^= h >> 16;
    return h;
}

static int floorDiv(int a, int b) { return a >= 0 ? a / b : -((-a + b - 1) / b); }

static void regionCentre(long seed, int rx, int rz, int* cx, int* cz) {
    const unsigned int h = mix(seed, rx, rz);
    *cx = rx * FORTRESS_REGION + 24 + (int)(h % 48u);
    *cz = rz * FORTRESS_REGION + 24 + (int)((h >> 8) % 48u);
}

void fortressNearest(long seed, int x, int z, int* cx, int* cz) {
    const int rx = floorDiv(x, FORTRESS_REGION), rz = floorDiv(z, FORTRESS_REGION);
    long best = -1;
    for (int i = -1; i <= 1; i++)
        for (int k = -1; k <= 1; k++) {
            int fx, fz; regionCentre(seed, rx + i, rz + k, &fx, &fz);
            const long d = (long)(fx - x) * (fx - x) + (long)(fz - z) * (fz - z);
            if (best < 0 || d < best) { best = d; *cx = fx; *cz = fz; }
        }
}

// Block of the fortress at (dx, y, dz) from its centre: -1 leaves the terrain.
static int fortressBlock(int dx, int y, int dz) {
    const int D = FORTRESS_DECK, H = FORTRESS_HALF;
    const int ax = abs(dx), az = abs(dz);
    if (ax <= H && az <= H) {
        // the hall
        if (y >= D - 3 && y <= D) return BLOCK_NETHER_BRICK;
        if (y < D - 3) return (y >= 10 && ax >= H - 1 && az >= H - 1) ? BLOCK_NETHER_BRICK : -1;
        if (y == D + 7) return (ax == H - 3 && az == H - 3) ? BLOCK_GLOWSTONE : BLOCK_NETHER_BRICK;
        if (y > D + 7) return -1;
        if (ax == H || az == H) {
            const int along = (ax == H) ? az : ax;
            if (along <= 1 && y <= D + 3) return BLOCK_AIR;                 // doorway
            if ((y == D + 3 || y == D + 4) && (along & 1) && along <= H - 3)
                return BLOCK_IRON_BARS;                                        // windows
            return BLOCK_NETHER_BRICK;
        }
        // inside: the throne with the spawner
        if (ax <= 1 && az <= 1 && y == D + 1) return BLOCK_NETHER_BRICK;
        if (dx == 0 && dz == 0 && y == D + 2) return BLOCK_MOB_SPAWNER;
        return BLOCK_AIR;
    }
    // the bridges, along x or z
    int a, p;
    if (az <= 2 && ax > H && ax <= H + FORTRESS_ARM) { a = ax - H; p = az; }
    else if (ax <= 2 && az > H && az <= H + FORTRESS_ARM) { a = az - H; p = ax; }
    else return -1;
    if (y == D || y == D - 1) return BLOCK_NETHER_BRICK;
    if (y == D + 1 && p == 2) return BLOCK_NETHER_BRICK;      // low wall
    if (y >= D + 1 && y <= D + 4) return BLOCK_AIR;
    const int m = a % 10;
    if (y == D - 2 && (m <= 2 || m == 9)) return BLOCK_NETHER_BRICK;   // arch shoulders
    if (y >= 12 && y < D - 2 && (m == 0 || m == 1)) return BLOCK_NETHER_BRICK;   // piers
    return -1;
}

void fortressColumn(long seed, int gx, int gz, unsigned char* col) {
    int cx, cz; fortressNearest(seed, gx, gz, &cx, &cz);
    const int dx = gx - cx, dz = gz - cz;
    const int R = FORTRESS_HALF + FORTRESS_ARM;
    if (abs(dx) > R || abs(dz) > R) return;
    if (abs(dx) > 2 && abs(dz) > 2 && (abs(dx) > FORTRESS_HALF || abs(dz) > FORTRESS_HALF)) return;
    for (int y = 1; y < WORLD_H - 1; y++) {
        const int b = fortressBlock(dx, y, dz);
        if (b >= 0) col[y] = (unsigned char)b;
    }
}

bool fortressContains(long seed, int x, int y, int z) {
    int cx, cz; fortressNearest(seed, x, z, &cx, &cz);
    const int dx = abs(x - cx), dz = abs(z - cz);
    if (y < FORTRESS_DECK - 1 || y > FORTRESS_DECK + 7) return false;
    if (dx <= FORTRESS_HALF && dz <= FORTRESS_HALF) return true;
    return (dx <= 2 || dz <= 2) && dx <= FORTRESS_HALF + FORTRESS_ARM && dz <= FORTRESS_HALF + FORTRESS_ARM;
}

void fortressTick() {
    if (g_dimension != DIM_NETHER) return;
    LocalPlayer* p = g_level.player;
    if (!p) return;
    static int s_tick = 0;
    if (++s_tick % 50) return;
    const long seed = worldGenSeed();
    int cx, cz; fortressNearest(seed, (int)floorf(p->x), (int)floorf(p->z), &cx, &cz);
    const float fx = cx + 0.5f - p->x, fz = cz + 0.5f - p->z;
    const float R = (float)(FORTRESS_HALF + FORTRESS_ARM + 8);
    if (fx * fx + fz * fz > R * R) return;
    if (!worldReady(&g_world, cx, cz)) return;
    // the spawner must still be there
    if (worldBlock(&g_world, cx, FORTRESS_DECK + 2, cz) != BLOCK_MOB_SPAWNER) return;

    static EntityList near;
    AABB box(cx - R, FORTRESS_DECK - 8.0f, cz - R, cx + R, FORTRESS_DECK + 16.0f, cz + R);
    const bool blazesFull = g_level.getEntitiesOfType(EntityTypes::IdBlaze, box, near) >= 4;
    const bool skelsFull = g_level.getEntitiesOfType(EntityTypes::IdWitherSkeleton, box, near) >= 3;
    if (blazesFull && skelsFull) return;
    const int kind = blazesFull ? EntityTypes::IdWitherSkeleton
                   : skelsFull  ? EntityTypes::IdBlaze
                   : (rand() % 3 == 0 ? EntityTypes::IdWitherSkeleton : EntityTypes::IdBlaze);

    for (int tries = 0; tries < 6; tries++) {
        int x, z;
        if (rand() % 3) {   // near the throne
            x = cx + rand() % 13 - 6; z = cz + rand() % 13 - 6;
        } else {            // out on a bridge
            const int a = FORTRESS_HALF + 2 + rand() % (FORTRESS_ARM - 4), s = rand() % 3 - 1;
            switch (rand() % 4) {
                case 0: x = cx + a; z = cz + s; break;
                case 1: x = cx - a; z = cz + s; break;
                case 2: x = cx + s; z = cz + a; break;
                default: x = cx + s; z = cz - a; break;
            }
        }
        const int y = FORTRESS_DECK + 1 + (rand() % 2);
        if (!worldReady(&g_world, x, z)) continue;
        if (worldBlock(&g_world, x, y, z) != BLOCK_AIR || worldBlock(&g_world, x, y + 1, z) != BLOCK_AIR) continue;
        const float px = x + 0.5f - p->x, pz = z + 0.5f - p->z;
        if (px * px + pz * pz < 8.0f * 8.0f) continue;
        if (kind == EntityTypes::IdWitherSkeleton && worldBlock(&g_world, x, y + 2, z) != BLOCK_AIR) continue;
        Mob* m = MobFactory::createMob(kind, &g_level);
        if (!m) return;
        m->moveTo(x + 0.5f, (float)y, z + 0.5f, (float)(rand() % 360), 0.0f);
        g_level.addEntity(m);
        return;
    }
}
