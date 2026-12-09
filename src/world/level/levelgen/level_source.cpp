#include "world/level/levelgen/level_source.h"
#include "world/level/world.h"
#include "world/level/chunk/chunk.h"
#include "world/level/levelgen/mcpegen.h"
#include "world/level/levelgen/gen_features.h"
#include "world/level/storage/level_storage.h"
#include "world/level/dimension.h"
#include "world/entity/npc/village_life.h"

#include <cstring>

void LevelSource::edgeColumn(unsigned char* col, int* skyFromY) const {
    const int sea = 64;
    for (int y = 0; y < WORLD_H; y++)
        col[y] = (y <= sea - 10) ? BLOCK_STONE : (y < sea) ? BLOCK_CALM_WATER : BLOCK_AIR;
    *skyFromY = sea - 1;
}

namespace {

class RandomLevelSource : public LevelSource {
public:
    void buildTerrain(World* w, long seed) {

        worldGenerateMCPE(w, seed, LevelStorage::getActiveGenMask());
        worldSettleLiquids(w);
    }
    void buildChunk(World* w, int cx, int cz) { chunkGenerateTerrain(w, cx, cz); }
    const char* label() const { return "Old"; }
};

class FlatLevelSource : public LevelSource {
public:

    void buildTerrain(World* w, long ) { worldGenerateWindow(w); }

    void buildChunk(World* w, int cx, int cz) {

        unsigned char col[WORLD_H];
        int sky;
        edgeColumn(col, &sky);

        for (int gz = cz * CHUNK_SZ; gz < cz * CHUNK_SZ + CHUNK_SZ; gz++)
            for (int gx = cx * CHUNK_SX; gx < cx * CHUNK_SX + CHUNK_SX; gx++)
                blockColumnPut(w, gx, gz, col);
    }

    void edgeColumn(unsigned char* col, int* skyFromY) const {
        std::memset(col, BLOCK_AIR, WORLD_H);
        col[0] = BLOCK_BEDROCK;
        col[1] = BLOCK_DIRT;
        col[2] = BLOCK_DIRT;
        col[3] = BLOCK_GRASS;
        *skyFromY = 3;
    }

    bool spawnsMobs() const { return false; }

    bool supportsGenFeatures() const { return false; }

    bool worldTypeHasBedrockFog() const { return false; }
    float clearColorScale() const { return 1.0f; }

    float horizonHeight() const { return 0.0f; }

    int forcedGameType() const { return 1; }
    const char* label() const { return "Flat"; }
};

class SkyLevelSource : public LevelSource {
public:

    void buildTerrain(World* w, long seed) {
        worldGenerateMCPE(w, seed, LevelStorage::getActiveGenMask());
        worldGuaranteeSkyLiquids(w, seed);
        worldSettleLiquids(w);
    }
    void buildChunk(World* w, int cx, int cz) { chunkGenerateTerrain(w, cx, cz); }
    bool floatingIslands() const { return true; }


    bool worldTypeHasBedrockFog() const { return false; }
    float clearColorScale() const { return 1.0f; }
    float horizonHeight() const { return 0.0f; }

    void edgeColumn(unsigned char* col, int* skyFromY) const {
        std::memset(col, BLOCK_AIR, WORLD_H);
        *skyFromY = 0;
    }

    float cloudHeight() const { return -16.0f; }
    const char* label() const { return "Sky"; }
};

// Skyblock: the void, a small L-shaped grass island with a tree and a starter
// chest at the world spawn, and a little sand island further out.
class SkyblockLevelSource : public LevelSource {
public:
    static const int OX = WORLD_W / 2, OZ = WORLD_D / 2, TOP = 64;
    // sand island, relative to the main one
    static const int SX = 34, SZ = 6;

    static unsigned char islandBlock(int rx, int y, int rz) {
        // main island: 6x6 minus a 3x3 corner, three layers
        if (rx >= -1 && rx <= 4 && rz >= -1 && rz <= 4 && !(rx >= 2 && rz >= 2)) {
            if (y == TOP) return BLOCK_GRASS;
            if (y == TOP - 1 || y == TOP - 2) return BLOCK_DIRT;
            if (y == TOP - 3 && rx == 0 && rz == 0) return BLOCK_BEDROCK;
        }
        // oak tree on the far end of the long arm
        const int tx = 4, tz = -1 + 1;
        if (rx == tx && rz == tz && y >= TOP + 1 && y <= TOP + 5) return BLOCK_LOG;
        {
            const int dx = rx - tx, dz = rz - tz, ax = dx < 0 ? -dx : dx, az = dz < 0 ? -dz : dz;
            if ((y == TOP + 3 || y == TOP + 4) && ax <= 2 && az <= 2 && !(ax == 2 && az == 2) && !(ax == 0 && az == 0))
                return BLOCK_LEAVES;
            if (y == TOP + 5 && ax <= 1 && az <= 1 && !(ax == 0 && az == 0) && !(ax == 1 && az == 1))
                return BLOCK_LEAVES;
            if (y == TOP + 6 && ax + az <= 1) return BLOCK_LEAVES;
        }
        // starter chest on the short arm
        if (rx == 0 && rz == 4 && y == TOP + 1) return BLOCK_CHEST;
        // sand island: 3x3, sandstone under two layers of sand, a cactus and a chest
        {
            const int dx = rx - SX, dz = rz - SZ;
            if (dx >= -1 && dx <= 1 && dz >= -1 && dz <= 1) {
                if (y == TOP || y == TOP - 1) return BLOCK_SAND;
                if (y == TOP - 2) return BLOCK_SANDSTONE;
            }
            if (dx == 0 && dz == 0 && y == TOP + 1) return BLOCK_CACTUS;
            if (dx == 1 && dz == 1 && y == TOP + 1) return BLOCK_CHEST;
        }
        return BLOCK_AIR;
    }

    void buildTerrain(World* w, long seed) {
        worldGenInit(seed, LevelStorage::getActiveGenMask());
        worldGenerateWindow(w);
    }

    void buildChunk(World* w, int cx, int cz) {
        if (g_dimension != DIM_OVERWORLD) { chunkGenerateTerrain(w, cx, cz); return; }
        unsigned char col[WORLD_H];
        for (int gz = cz * CHUNK_SZ; gz < cz * CHUNK_SZ + CHUNK_SZ; gz++)
            for (int gx = cx * CHUNK_SX; gx < cx * CHUNK_SX + CHUNK_SX; gx++) {
                std::memset(col, BLOCK_AIR, WORLD_H);
                const int rx = gx - OX, rz = gz - OZ;
                if (rx >= -4 && rx <= SX + 4 && rz >= -4 && rz <= SZ + 4)
                    for (int y = TOP - 4; y <= TOP + 7; y++) col[y] = islandBlock(rx, y, rz);
                blockColumnPut(w, gx, gz, col);
            }
        // fill the two chests once the chunk is live
        const int c0x = (OX + 0) >> 4, c0z = (OZ + 4) >> 4;
        if (cx == c0x && cz == c0z) villageQueueSpawn(VL_CHEST, 2, OX + 0, TOP + 1, OZ + 4);
        const int c1x = (OX + SX + 1) >> 4, c1z = (OZ + SZ + 1) >> 4;
        if (cx == c1x && cz == c1z) villageQueueSpawn(VL_CHEST, 3, OX + SX + 1, TOP + 1, OZ + SZ + 1);
    }

    bool skyblock() const { return true; }
    bool supportsGenFeatures() const { return false; }
    bool worldTypeHasBedrockFog() const { return false; }
    float clearColorScale() const { return 1.0f; }
    float horizonHeight() const { return 0.0f; }

    void edgeColumn(unsigned char* col, int* skyFromY) const {
        std::memset(col, BLOCK_AIR, WORLD_H);
        *skyFromY = 0;
    }
    const char* label() const { return "Skyblock"; }
};

RandomLevelSource s_random;
SkyblockLevelSource s_skyblock;
FlatLevelSource   s_flat;
SkyLevelSource    s_sky;

}

LevelSource& levelSourceFor(int worldType) {

    if (worldType == WORLD_TYPE_FLAT) return s_flat;
    if (worldType == WORLD_TYPE_SKY)  return s_sky;
    if (worldType == WORLD_TYPE_SKYBLOCK) return s_skyblock;
    return s_random;
}

void activeBorderColumn(unsigned char* col, int* skyFromY) {

    switch (LevelStorage::getActiveBorder()) {
        case LevelStorage::WORLD_BORDER_OCEAN:     levelSourceFor(WORLD_TYPE_OLD).edgeColumn(col, skyFromY);  return;
        case LevelStorage::WORLD_BORDER_SUPERFLAT: levelSourceFor(WORLD_TYPE_FLAT).edgeColumn(col, skyFromY); return;
        case LevelStorage::WORLD_BORDER_VOID:      levelSourceFor(WORLD_TYPE_SKY).edgeColumn(col, skyFromY);  return;
    }
    activeLevelSource().edgeColumn(col, skyFromY);
}

LevelSource& activeLevelSource() {
    return levelSourceFor(LevelStorage::getActiveWorldType());
}
