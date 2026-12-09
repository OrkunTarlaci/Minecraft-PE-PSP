#ifndef MCPEGEN_H__
#define MCPEGEN_H__

struct World;

void worldGenerateMCPE(World* w, long seed, int genMask);

void worldGenerateWindow(World* w);

void worldGuaranteeSkyLiquids(World* w, long seed);

void worldGenInit(long seed, int genMask);
void worldGenFree();
// Seed the terrain generator runs with (structures are placed from it).
long worldGenSeed();
// Overworld biome (BiomeId) at block column x, z; -1 when no generator is up.
int worldBiomeAt(int x, int z);
// How swampy block column x, z is, 0..1 (smooth across the biome edge).
float worldSwampWeight(int x, int z);
// The same from raw climate (downfall already multiplied by temperature).
float swampWeight(float temperature, float downfallT);

void chunkGenerateTerrain(World* w, int cx, int cz);

bool chunkPostProcessPhase(World* w, int cx, int cz, int phase);

void worldPlaceMushrooms(World* w);

void worldPlaceFlowers(World* w);

#endif
