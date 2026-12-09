#ifndef MCPEGEN_INTERNAL_H__
#define MCPEGEN_INTERNAL_H__

#include "world/level/levelgen/Random.h"
#include "world/level/levelgen/PerlinNoise.h"

#define BIOME_ZOOM        1.0f
#define BIOME_TEMP_SCALE  (BIOME_ZOOM / 80.0f)
#define BIOME_DOWN_SCALE  (BIOME_ZOOM / 40.0f)
#define BIOME_NOISE_SCALE (1.0f / 4.0f)
// Great deserts: a very wide noise (features ~1000 blocks across) that dries
// and heats the climate where it is high, so whole regions turn to desert
// (savanna around the edges) on top of the small ordinary deserts.
#define GREAT_DESERT_SCALE  0.0015f
#define GREAT_DESERT_START  0.55f
inline void applyGreatDesert(float v, float& t, float& d) {
    float m = (v - GREAT_DESERT_START) / 0.3f;
    if (m <= 0.0f) return;
    if (m > 1.0f) m = 1.0f;
    t += m * (0.99f - t);
    d *= 1.0f - m;
}

struct World;

struct McpeGen {
    Random random;
    Random rndTemp, rndDownfall, rndNoise;

    PerlinNoise lperlinNoise1, lperlinNoise2, perlinNoise1, perlinNoise2, perlinNoise3,
                scaleNoise, depthNoise, forestNoise;
    PerlinNoise temperatureMap, downfallMap, noiseMap;

    Random rndSky;
    PerlinNoise skyBottom0, skyBottom1;
    Random rndDesert;
    PerlinNoise desertMap;
    bool mSky;

    float* buffer;
    float *pnr, *ar, *br, *sr, *dr;
    float *rawTemp, *rawDownfall, *rawNoise, *rawDesert;
    float mTemp[16 * 16], mDownfall[16 * 16];
    float sandBuffer[16 * 16], gravelBuffer[16 * 16], depthBuffer[16 * 16];
    long  worldSeed;

    McpeGen(long seed);
    ~McpeGen();

    void computeBiome(int chunkX, int chunkZ);
    float* getHeights(int x, int y, int z, int xSize, int ySize, int zSize);
    void prepareChunk(World* w, int chunkX, int chunkZ);
    void prepareSkyChunk(World* w, int chunkX, int chunkZ);
    void buildSurfacesChunk(World* w, int chunkX, int chunkZ);

    bool postProcessPhase(World* w, int chunkX, int chunkZ, int phase);

    // Villages (feature_village.cpp): builds the part of a village that falls in
    // this chunk's populate area, if any.
    void villageCell(World* w, int chunkX, int chunkZ);
    void villageLookup(int cellX, int cellZ, void* outVillage);
    // Desert pyramids and swamp huts (feature_temples.cpp)
    void templeCell(World* w, int chunkX, int chunkZ);
#ifdef VILLAGE_DEBUG
    void villageDebugDump();
#endif
    // Other dimensions (nether_gen.cpp)
    void netherChunk(World* w, int chunkX, int chunkZ);
    bool netherPost(World* w, int chunkX, int chunkZ, int phase);
    void endChunk(World* w, int chunkX, int chunkZ);

    int mPhaseBiome;
};

#endif
