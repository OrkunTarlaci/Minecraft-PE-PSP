#include "world/level/mob_spawner.h"
#include "world/level/level.h"
#include "world/level/world.h"
#include "world/level/chunk/chunk.h"
#include "world/entity/local_player.h"
#include "world/entity/mob.h"
#include "world/entity/mob_factory.h"
#include "world/entity/mob_category.h"
#include "world/inventory/inventory.h"
#include "world/entity/entity_types.h"
#include "world/entity/animal/animal.h"
#include "world/entity/monster/monster.h"
#include "world/difficulty.h"
#include "world/level/dimension.h"
#include "world/entity/extra_mobs.h"
#include "world/level/levelgen/Random.h"
#include "world/level/levelgen/mcpegen.h"
#include "world/level/levelgen/biome.h"
#include <pspkernel.h>
#include <cmath>

namespace MobSpawner {

struct SpawnEntry { int mobId, weight, minCount, maxCount; };
static const SpawnEntry CREATURE_TABLE[] = {
    { EntityTypes::IdSheep,   12, 2, 3 },
    { EntityTypes::IdPig,     10, 1, 3 },
    { EntityTypes::IdChicken, 10, 2, 4 },
    { EntityTypes::IdCow,      8, 2, 3 },
    { EntityTypes::IdWolf,     5, 2, 4 },   // only takes where trees stand (Wolf::canSpawn)
    { EntityTypes::IdHorse,    4, 2, 5 },   // only on open grass (Horse::canSpawn)
    { EntityTypes::IdDonkey,   1, 1, 2 },
    { EntityTypes::IdOcelot,   2, 1, 2 },
};
static const int CREATURE_COUNT = (int)(sizeof(CREATURE_TABLE) / sizeof(CREATURE_TABLE[0]));
static const int CREATURE_TOTAL_WEIGHT = 52;

static const SpawnEntry MONSTER_TABLE[] = {
    { EntityTypes::IdZombie,   12, 2, 4 },
    { EntityTypes::IdSpider,    8, 2, 3 },
    { EntityTypes::IdSkeleton,  6, 1, 3 },
    { EntityTypes::IdCreeper,   4, 1, 1 },
    { EntityTypes::IdEnderman,  5, 1, 2 },   // night on the surface and in dark places
    { EntityTypes::IdSlime,     4, 1, 3 },   // deep down, or swamps at night (Slime::canSpawn)
    { EntityTypes::IdWitch,     1, 1, 1 },
};
static const int MONSTER_COUNT = (int)(sizeof(MONSTER_TABLE) / sizeof(MONSTER_TABLE[0]));

static const int MONSTER_TOTAL_WEIGHT = 40;

// Nether and End have their own monsters and no animals.
static const SpawnEntry NETHER_TABLE[] = {
    { EntityTypes::IdPigZombie, 10, 2, 4 },
    { EntityTypes::IdMagmaCube,  5, 1, 3 },   // about as common as endermen
    { EntityTypes::IdEnderman,   4, 1, 2 },   // a little more common here than at night up top
};
// (blazes come from the fortresses, see nether_fortress.cpp)
static const int NETHER_COUNT = 3, NETHER_TOTAL_WEIGHT = 19;
static const SpawnEntry END_TABLE[] = {
    { EntityTypes::IdEnderman, 10, 1, 4 },
};
static const int END_COUNT = 1, END_TOTAL_WEIGHT = 10;

static const int MIN_SPAWN_DISTANCE = 24;

static const int MAX_SPAWN_CLUSTER = 4;

static const int SPAWN_ATTEMPTS = 8;

static const SpawnEntry& pickWeighted(const SpawnEntry* table, int n, int totalWeight,
                                      Random& rng) {
    int r = rng.nextInt(totalWeight);
    for (int i = 0; i < n; i++) {
        r -= table[i].weight;
        if (r < 0) return table[i];
    }
    return table[n - 1];
}

static Random s_rng((long)sceKernelGetSystemTimeLow());

typedef char assert_order_fits[((WORLD_W / 16) * (WORLD_D / 16) <= 256) ? 1 : -1];

static bool spawnOk(Level* L, int x, int y, int z) {
    if (y <= 0 || y + 1 >= WORLD_H) return false;
    if (!L->isSolidBlockingTile(x, y - 1, z)) return false;
    if (L->isSolidBlockingTile(x, y, z))      return false;
    if (L->isSolidBlockingTile(x, y + 1, z))  return false;
    unsigned char here = (unsigned char)L->getTile(x, y, z);
    if (isWaterId(here) || isLavaId(here)) return false;
    return true;
}

static const int SKY_ANCHOR_TRIES = 16;

static bool skyWorld() { return activeLevelSource().floatingIslands(); }

static int creatureY(Level* L, int x, int z) {
    const int top = L->getTopSolidBlock(x, z);
    if (!skyWorld()) return top;
    int ys[8], n = 0;
    for (int y = top; y > 0 && n < 8; y--)
        if (spawnOk(L, x, y, z)) { ys[n++] = y; y -= 2; }
    return n ? ys[s_rng.nextInt(n)] : top;
}

static int creatureYNear(Level* L, int x, int z, int refY) {
    if (!skyWorld()) {
        // under trees: down through the leaves to the ground
        const int top = L->getTopSolidBlock(x, z);
        for (int y = top; y > 1 && y > top - 24; y--)
            if (spawnOk(L, x, y, z) && L->getTile(x, y - 1, z) == BLOCK_GRASS) return y;
        return top;
    }
    for (int d = 0; d <= 6; d++) {
        if (spawnOk(L, x, refY - d, z)) return refY - d;
        if (d && spawnOk(L, x, refY + d, z)) return refY + d;
    }
    return -1;
}

// Java's animals only spawn on grass (no herds on sand, stone or snow fields
// without grass under the snow). Ocelots also take jungle leaves.
static bool grassUnder(Level* L, int mobId, int x, int y, int z) {
    const unsigned char below = (unsigned char)L->getTile(x, y - 1, z);
    if (mobId == EntityTypes::IdOcelot) return below == BLOCK_GRASS || below == BLOCK_LEAVES;
    return below == BLOCK_GRASS;
}

// Every creature in memory, loaded or not: generation-time herds stay in the
// entity list while their chunks are away, so this keeps PSP memory bounded.
// The grass a herd stands on: under trees the top solid block is leaves, so
// look down through the canopy for a grass block with room above it.
static int grassY(Level* L, int mobId, int x, int z) {
    const int top = L->getTopSolidBlock(x, z);
    for (int y = top; y > 1 && y > top - 24; y--)
        if (spawnOk(L, x, y, z) && grassUnder(L, mobId, x, y, z)) return y;
    return -1;
}

static int creaturesInMemory(Level* L) {
    int n = 0;
    for (size_t i = 0; i < L->entities.size(); i++) {
        Entity* e = L->entities[i];
        if (e && !e->removed && MobCategory::baseTypeOf(e->getEntityTypeId()) == EntityTypes::BaseCreature) n++;
    }
    return n;
}
static const int MAX_CREATURES_IN_MEMORY = 160;

static int s_genQueue[256][2];
static int s_genHead = 0, s_genTail = 0;

void chunkGenerated(int cx, int cz) {
    if (g_dimension != DIM_OVERWORLD) return;
    const int next = (s_genTail + 1) & 255;
    if (next == s_genHead) return;           // full: this chunk goes without
    s_genQueue[s_genTail][0] = cx; s_genQueue[s_genTail][1] = cz;
    s_genTail = next;
}

// Java WorldEntitySpawner.performWorldGenSpawning: while rand < 0.1 a herd
// of one kind is placed in the chunk (so about one chunk in ten has animals,
// and more than one herd now and then).
static void spawnGenChunk(Level* level, int cx, int cz) {
    if (!level->hasChunksAt(cx * 16, 0, cz * 16, cx * 16 + 15, 0, cz * 16 + 15)) return;
    if (creaturesInMemory(level) >= MAX_CREATURES_IN_MEMORY) return;
    while (s_rng.nextFloat() < 0.25f) {
        const SpawnEntry& e = pickWeighted(CREATURE_TABLE, CREATURE_COUNT, CREATURE_TOTAL_WEIGHT, s_rng);
        const int count = e.minCount + s_rng.nextInt(1 + e.maxCount - e.minCount);
        const int x0 = cx * 16 + s_rng.nextInt(16), z0 = cz * 16 + s_rng.nextInt(16);
        int x = x0, z = z0;
        for (int c = 0; c < count; c++) {
            for (int a = 0; a < 4; a++) {
                const int y = skyWorld() ? creatureY(level, x, z) : grassY(level, e.mobId, x, z);
                if (y > 0 && spawnOk(level, x, y, z) && grassUnder(level, e.mobId, x, y, z)) {
                    Mob* m = MobFactory::createMob(e.mobId, level);
                    if (!m) return;
                    m->moveTo(x + 0.5f, (float)y, z + 0.5f, s_rng.nextFloat() * 360.0f, 0.0f);
                    if (!m->canSpawn()) { delete m; break; }
                    if (s_rng.nextInt(2) == 0) ((Animal*)m)->setAge(-24000);
                    level->addEntity(m);
                    break;
                }
                x += s_rng.nextInt(5) - s_rng.nextInt(5);
                z += s_rng.nextInt(5) - s_rng.nextInt(5);
                if (x < cx * 16 || x >= cx * 16 + 16 || z < cz * 16 || z >= cz * 16 + 16) { x = x0; z = z0; }
            }
        }
    }
}

static void spawnCreatures(Level* level) {
    LocalPlayer* p = level->player;
    if (!p) return;

    float pfy = p->y - p->heightOffset;

    int mobCount = level->countInstanceOfBaseType(MobCategory::creature.baseType);
    for (int attempt = 0; attempt < SPAWN_ATTEMPTS; attempt++) {
        if (mobCount > MobCategory::creature.maxPerLevel) return;

#if WORLD_SIZE_CHUNKS
        int cx = s_rng.nextInt(WORLD_W / 16);
        int cz = s_rng.nextInt(WORLD_D / 16);
#else
        // Infinite world: pick from the resident window around the player, and
        // only from chunks that are fully streamed in.
        int cx = ((int)floorf(p->x) >> 4) - WORLD_CHUNKS_X / 2 + s_rng.nextInt(WORLD_CHUNKS_X);
        int cz = ((int)floorf(p->z) >> 4) - WORLD_CHUNKS_Z / 2 + s_rng.nextInt(WORLD_CHUNKS_Z);
        if (!level->hasChunksAt(cx * 16, 0, cz * 16, cx * 16 + 15, 0, cz * 16 + 15)) continue;
#endif
        int bx = cx * 16 + s_rng.nextInt(16);
        int bz = cz * 16 + s_rng.nextInt(16);
        int by = skyWorld() ? creatureY(level, bx, bz) : grassY(level, EntityTypes::IdCow, bx, bz);
        if (by < 0) continue;
        for (int t = 0; skyWorld() && t < SKY_ANCHOR_TRIES && !spawnOk(level, bx, by, bz); t++) {
            bx = cx * 16 + s_rng.nextInt(16);
            bz = cz * 16 + s_rng.nextInt(16);
            by = creatureY(level, bx, bz);
        }
        if (!spawnOk(level, bx, by, bz)) continue;

        float dx = bx + 0.5f - p->x, dy = by - pfy, dz = bz + 0.5f - p->z;
        if (dx * dx + dy * dy + dz * dz < (float)(MIN_SPAWN_DISTANCE * MIN_SPAWN_DISTANCE)) continue;

        const SpawnEntry& e = pickWeighted(CREATURE_TABLE, CREATURE_COUNT,
                                           CREATURE_TOTAL_WEIGHT, s_rng);
        int cluster = e.minCount + s_rng.nextInt(1 + e.maxCount - e.minCount);
        for (int i = 0; i < cluster; i++) {
            int sx = bx + s_rng.nextInt(6) - s_rng.nextInt(6);
            int sz = bz + s_rng.nextInt(6) - s_rng.nextInt(6);
            int sy = creatureYNear(level, sx, sz, by);
            if (!spawnOk(level, sx, sy, sz)) continue;
            Mob* m = MobFactory::createMob(e.mobId, level);
            if (!m) continue;
            m->moveTo(sx + 0.5f, (float)sy, sz + 0.5f, s_rng.nextFloat() * 360.0f, 0.0f);

            if (!m->canSpawn() || !grassUnder(level, e.mobId, sx, sy, sz)) { delete m; continue; }

            if (s_rng.nextInt(2) == 0) ((Animal*)m)->setAge(-24000);
            level->addEntity(m);
            mobCount++;
        }
    }
}

static const int SURFACE_PROBE_ODDS = 4;
static const int PROBE_SNAP = 8;

static int probeStandableY(Level* L, int x, int z) {

    if (SURFACE_PROBE_ODDS > 0 && s_rng.nextInt(SURFACE_PROBE_ODDS) == 0) {
        int y = L->getTopSolidBlock(x, z);
        return spawnOk(L, x, y, z) ? y : -1;
    }
    int y0 = s_rng.nextInt(WORLD_H);
    for (int d = 0; d <= PROBE_SNAP; d++) {
        if (spawnOk(L, x, y0 - d, z)) return y0 - d;
        if (d && spawnOk(L, x, y0 + d, z)) return y0 + d;
    }
    return -1;
}

static void spawnMonsters(Level* level) {
    LocalPlayer* p = level->player;
    if (!p) return;
    if (level->getDifficulty() == Difficulty::PEACEFUL) return;

    int pcx = (int)floorf(p->x / 16.0f);
    int pcz = (int)floorf(p->z / 16.0f);

    const int R = 96 / 16;

    int mobCount = level->countInstanceOfBaseType(MobCategory::monster.baseType);
    if (mobCount > MobCategory::monster.maxPerLevel) return;

    for (int attempt = 0; attempt < SPAWN_ATTEMPTS; attempt++) {
        if (mobCount > MobCategory::monster.maxPerLevel) return;

        int cx = pcx + s_rng.nextInt(2 * R + 1) - R;
        int cz = pcz + s_rng.nextInt(2 * R + 1) - R;

        if (!level->hasChunksAt(cx * 16, 0, cz * 16, cx * 16 + 15, 0, cz * 16 + 15)) continue;

        int xStart = cx * 16 + s_rng.nextInt(16);
        int zStart = cz * 16 + s_rng.nextInt(16);
        int yStart = probeStandableY(level, xStart, zStart);
        if (yStart < 0) continue;

        if (level->isSolidBlockingTile(xStart, yStart, zStart)) continue;
        if (level->getTile(xStart, yStart, zStart) != BLOCK_AIR) continue;
        // swamps at night: slimes come up on the surface
        const bool swampHere = g_dimension == DIM_OVERWORLD && yStart > 50 && yStart < 80 &&
                               worldBiomeAt(xStart, zStart) == B_SWAMP;

        int clusterSize = 0;
        for (int pack = 0; pack < 3 && clusterSize < MAX_SPAWN_CLUSTER; pack++) {
            int x = xStart, y = yStart, z = zStart;
            const SpawnEntry* type = 0;
            int packMax = 0, packCount = 0;

            for (int tries = 0; tries < 4; tries++) {
                if (type && packCount > packMax) break;

                x += s_rng.nextInt(6) - s_rng.nextInt(6);
                z += s_rng.nextInt(6) - s_rng.nextInt(6);
                if (!spawnOk(level, x, y, z)) continue;

                float xx = x + 0.5f, yy = (float)y, zz = z + 0.5f;
                if (level->getNearestPlayer(xx, yy, zz, (float)MIN_SPAWN_DISTANCE)) continue;

                if (!type) {
                    const bool nether = g_dimension == DIM_NETHER, end = g_dimension == DIM_END;
                    const int total = nether ? NETHER_TOTAL_WEIGHT : end ? END_TOTAL_WEIGHT : MONSTER_TOTAL_WEIGHT;
                    type = nether ? &pickWeighted(NETHER_TABLE, NETHER_COUNT, NETHER_TOTAL_WEIGHT, s_rng)
                         : end    ? &pickWeighted(END_TABLE, END_COUNT, END_TOTAL_WEIGHT, s_rng)
                                  : &pickWeighted(MONSTER_TABLE, MONSTER_COUNT, MONSTER_TOTAL_WEIGHT, s_rng);
                    if (swampHere && s_rng.nextInt(3) == 0)
                        for (int k = 0; k < MONSTER_COUNT; k++)
                            if (MONSTER_TABLE[k].mobId == EntityTypes::IdSlime) type = &MONSTER_TABLE[k];

                    int typeMax = (int)(1.5f * type->weight * MobCategory::monster.maxPerLevel)
                                  / total;
                    if (level->countInstanceOfType(type->mobId) >= typeMax) break;
                    packMax = type->minCount + s_rng.nextInt(1 + type->maxCount - type->minCount);
                }

                // zombie villagers: rare (one zombie in fifty)
                const int mobId = (type->mobId == EntityTypes::IdZombie && s_rng.nextInt(50) == 0)
                                  ? EntityTypes::IdZombieVillager : type->mobId;
                Mob* m = MobFactory::createMob(mobId, level);
                if (!m) continue;
                m->moveTo(xx, yy, zz, s_rng.nextFloat() * 360.0f, 0.0f);

                if (!m->canSpawn()) { delete m; continue; }
                level->addEntity(m);
                packCount++;
                mobCount++;
                if (++clusterSize >= MAX_SPAWN_CLUSTER) break;
            }
        }
    }
}

static const int GEN_CREATURE_CAP = 40;

void populateInitial(Level* level) {
    // Starting herds now come from chunkGenerated(), for the first area and
    // for every chunk generated later alike; placing them here as well would
    // double the animals around the spawn.
    if (level) return;

    if (!level->player || level->player->inventory->isCreative()) return;

    if (!activeLevelSource().spawnsMobs()) return;

    s_rng.setSeed(worldSeed());
    const float CREATURE_PROBABILITY = 0.08f;
    const int NCHUNKS = (WORLD_W / 16) * (WORLD_D / 16);

    unsigned char order[256];
    for (int i = 0; i < NCHUNKS; i++) order[i] = (unsigned char)i;
    for (int i = NCHUNKS - 1; i > 0; i--) {
        int j = s_rng.nextInt(i + 1);
        unsigned char t = order[i]; order[i] = order[j]; order[j] = t;
    }

    for (int oi = 0; oi < NCHUNKS; oi++) {
        int cx = order[oi] % (WORLD_W / 16), cz = order[oi] / (WORLD_W / 16);
        int xo = cx * 16, zo = cz * 16;
        while (s_rng.nextFloat() < CREATURE_PROBABILITY) {
            if (level->countInstanceOfBaseType(MobCategory::creature.baseType)
                    >= GEN_CREATURE_CAP) return;
            const SpawnEntry& e = pickWeighted(CREATURE_TABLE, CREATURE_COUNT,
                                               CREATURE_TOTAL_WEIGHT, s_rng);
            int count = e.minCount + s_rng.nextInt(1 + e.maxCount - e.minCount);
            int x = xo + s_rng.nextInt(16), z = zo + s_rng.nextInt(16);
            int packY = creatureY(level, x, z);
            for (int t = 0; skyWorld() && t < SKY_ANCHOR_TRIES && !spawnOk(level, x, packY, z); t++) {
                x = xo + s_rng.nextInt(16); z = zo + s_rng.nextInt(16);
                packY = creatureY(level, x, z);
            }
            int startX = x, startZ = z;
            for (int c = 0; c < count; c++) {
                for (int a = 0; a < 4; a++) {
                    int y = creatureYNear(level, x, z, packY);
                    if (spawnOk(level, x, y, z)) {
                        Mob* m = MobFactory::createMob(e.mobId, level);
                        if (!m) return;
                        m->moveTo(x + 0.5f, (float)y, z + 0.5f, s_rng.nextFloat() * 360.0f, 0.0f);
                        if ((e.mobId == EntityTypes::IdWolf || e.mobId == EntityTypes::IdHorse ||
                             e.mobId == EntityTypes::IdDonkey) && !m->canSpawn()) { delete m; break; }

                        if (s_rng.nextInt(2) == 0) ((Animal*)m)->setAge(-24000);
                        level->addEntity(m);
                        break;
                    }
                    x += s_rng.nextInt(5) - s_rng.nextInt(5);
                    z += s_rng.nextInt(5) - s_rng.nextInt(5);

                    while (x < xo || x >= xo + 16 || z < zo || z >= zo + 16) {
                        x = startX + s_rng.nextInt(5) - s_rng.nextInt(5);
                        z = startZ + s_rng.nextInt(5) - s_rng.nextInt(5);
                    }
                }
            }
        }
    }
}

void tick(Level* level, bool spawnEnemies, bool spawnFriendlies) {

    if (!level->player) return;

    if (!activeLevelSource().spawnsMobs()) return;

    // animals and fish come in creative too, as in the real game
    if (spawnFriendlies && g_dimension == DIM_OVERWORLD) spawnCreatures(level);
    if (s_genHead != s_genTail && g_dimension == DIM_OVERWORLD) {
        const int cx = s_genQueue[s_genHead][0], cz = s_genQueue[s_genHead][1];
        s_genHead = (s_genHead + 1) & 255;
        spawnGenChunk(level, cx, cz);
    }
    ExtraMobs::spawnWaterMobs(level);
    // monsters come at night in creative too (Java); they leave a creative
    // player alone (Monster::findAttackTarget)
    if (spawnEnemies) spawnMonsters(level);
}

}
