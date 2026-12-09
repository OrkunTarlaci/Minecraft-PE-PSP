#include <cstdio>
#include "world/level/levelgen/stronghold.h"
#include "world/level/levelgen/mcpegen.h"
#include "world/level/chunk/chunk_cache.h"
#include "world/level/levelgen/features.h"
#include "world/level/levelgen/caves.h"
#include "world/level/levelgen/gen_features.h"
#include "world/level/levelgen/PerlinNoise.h"
#include "world/level/world.h"

#include <stdlib.h>
#include <math.h>
#include <pspkernel.h>
#include <pspthreadman.h>

#include "world/level/levelgen/mcpegen_internal.h"
#include "world/level/levelgen/biome.h"
#include "world/level/dimension.h"
#include "world/entity/npc/village_life.h"
#include "world/entity/entity_types.h"
#include "world/level/levelgen/Random.h"

#define MCPE_DEPTH    128
#define NCELL_W       4
#define NCELL_H       8

McpeGen::McpeGen(long seed)
  : random(seed),

    rndTemp((long)((unsigned int)seed * 9871u)),
    rndDownfall((long)((unsigned int)seed * 39811u)),
    rndNoise((long)((unsigned int)seed * 543321u)),
    lperlinNoise1(&random, 16), lperlinNoise2(&random, 16), perlinNoise1(&random, 8),
    perlinNoise2(&random, 4), perlinNoise3(&random, 4),
    scaleNoise(&random, 10), depthNoise(&random, 16), forestNoise(&random, 8),
    temperatureMap(&rndTemp, 4), downfallMap(&rndDownfall, 4), noiseMap(&rndNoise, 2),
    rndSky((long)((unsigned int)seed * 7919u)), skyBottom0(&rndSky, 8), skyBottom1(&rndSky, 8),
    rndDesert((long)((unsigned int)seed * 77777u)), desertMap(&rndDesert, 2),
    mSky(false),
    buffer(0), pnr(0), ar(0), br(0), sr(0), dr(0),
    rawTemp(0), rawDownfall(0), rawNoise(0), rawDesert(0), worldSeed(seed)
{
    buffer = new float[1024];
}
McpeGen::~McpeGen() {
    delete[] buffer; delete[] pnr; delete[] ar; delete[] br; delete[] sr; delete[] dr;
    delete[] rawTemp; delete[] rawDownfall; delete[] rawNoise; delete[] rawDesert;
}

float* McpeGen::getHeights(int x, int y, int z, int xSize, int ySize, int zSize) {
    float s = 1 * 684.412f;
    float hs = 1 * 684.412f;

    sr = scaleNoise.getRegion(sr, x, z, xSize, zSize, 1.121f, 1.121f, 0.5f);
    dr = depthNoise.getRegion(dr, x, z, xSize, zSize, 200.0f, 200.0f, 0.5f);

    pnr = perlinNoise1.getRegion(pnr, (float)x, (float)y, (float)z, xSize, ySize, zSize, s / 80.0f, hs / 160.0f, s / 80.0f);
    ar = lperlinNoise1.getRegion(ar, (float)x, (float)y, (float)z, xSize, ySize, zSize, s, hs, s);
    br = lperlinNoise2.getRegion(br, (float)x, (float)y, (float)z, xSize, ySize, zSize, s, hs, s);

    int p = 0;
    int pp = 0;

    int wScale = 16 / xSize;
    for (int xx = 0; xx < xSize; xx++) {
        int xp = xx * wScale + wScale / 2;
        for (int zz = 0; zz < zSize; zz++) {
            int zp = zz * wScale + wScale / 2;
            float temperature = mTemp[xp * 16 + zp];
            float downfall = mDownfall[xp * 16 + zp] * temperature;
            float dd = 1 - downfall;
            dd = dd * dd;
            dd = dd * dd;
            dd = 1 - dd;

            float scale = ((sr[pp] + 256.0f) / 512);
            scale *= dd;
            if (scale > 1) scale = 1;

            float depth = (dr[pp] / 8000.0f);
            if (depth < 0) depth = -depth * 0.3f;
            depth = depth * 3.0f - 2.0f;

            if (depth < 0) {
                depth = depth / 2;
                if (depth < -1) depth = -1;
                depth = depth / 1.4f;
                depth /= 2;
                scale = 0;
            } else {
                if (depth > 1) depth = 1;
                depth = depth / 8;
            }

            if (scale < 0) scale = 0;
            scale = (scale) + 0.5f;
            depth = depth * ySize / 16;

            float yCenter = ySize / 2.0f + depth * 4;
            // swamps lie low and flat, half in shallow water (sea level 63)
            const float swamp = mSky ? 0.0f : swampWeight(temperature, downfall);

            pp++;

            for (int yy = 0; yy < ySize; yy++) {
                float val = 0;

                float yOffs = (yy - (yCenter)) * 12 / scale;
                if (yOffs < 0) yOffs *= 4;

                float bb = ar[p] / 512;
                float cc = br[p] / 512;

                float v = (pnr[p] / 10 + 1) / 2;
                if (v < 0) val = bb;
                else if (v > 1) val = cc;
                else val = bb + (cc - bb) * v;
                if (swamp > 0.0f) {
                    // hummocks of a block or two: ground just above and
                    // just under the water
                    float bump = (bb + (cc - bb) * (v < 0 ? 0 : v > 1 ? 1 : v)) / 16.0f;
                    if (bump < -1.6f) bump = -1.6f;
                    if (bump > 1.6f) bump = 1.6f;
                    const float flat = (62.9f - (float)(yy * NCELL_H) + bump) * 0.35f;
                    val = (val - yOffs) * (1.0f - swamp) + flat * swamp;
                } else val -= yOffs;

                if (yy > ySize - 4) {
                    float slide = (yy - (ySize - 4)) / (4 - 1.0f);
                    val = val * (1 - slide) + -10 * slide;
                }

                buffer[p] = val;
                p++;
            }
        }
    }
    return buffer;
}

void McpeGen::prepareChunk(World* w, int chunkX, int chunkZ) {
    int xChunks = 16 / NCELL_W;
    int xSize = xChunks + 1;
    int ySize = 128 / NCELL_H + 1;
    int zSize = xChunks + 1;

    getHeights(chunkX * xChunks, 0, chunkZ * xChunks, xSize, ySize, zSize);
    if (mSky) { prepareSkyChunk(w, chunkX, chunkZ); return; }

    for (int xc = 0; xc < xChunks; xc++) {
        for (int zc = 0; zc < xChunks; zc++) {
            for (int yc = 0; yc < 128 / NCELL_H; yc++) {
                float yStep = 1 / (float) NCELL_H;
                float s0 = buffer[((xc + 0) * zSize + (zc + 0)) * ySize + (yc + 0)];
                float s1 = buffer[((xc + 0) * zSize + (zc + 1)) * ySize + (yc + 0)];
                float s2 = buffer[((xc + 1) * zSize + (zc + 0)) * ySize + (yc + 0)];
                float s3 = buffer[((xc + 1) * zSize + (zc + 1)) * ySize + (yc + 0)];

                float s0a = (buffer[((xc + 0) * zSize + (zc + 0)) * ySize + (yc + 1)] - s0) * yStep;
                float s1a = (buffer[((xc + 0) * zSize + (zc + 1)) * ySize + (yc + 1)] - s1) * yStep;
                float s2a = (buffer[((xc + 1) * zSize + (zc + 0)) * ySize + (yc + 1)] - s2) * yStep;
                float s3a = (buffer[((xc + 1) * zSize + (zc + 1)) * ySize + (yc + 1)] - s3) * yStep;

                for (int y = 0; y < NCELL_H; y++) {
                    float xStep = 1 / (float) NCELL_W;
                    float _s0 = s0;
                    float _s1 = s1;
                    float _s0a = (s2 - s0) * xStep;
                    float _s1a = (s3 - s1) * xStep;

                    for (int x = 0; x < NCELL_W; x++) {
                        float zStep = 1 / (float) NCELL_W;
                        float val = _s0;
                        float vala = (_s1 - _s0) * zStep;

                        for (int z = 0; z < NCELL_W; z++) {
                            int lx = xc * NCELL_W + x;
                            int lz = zc * NCELL_W + z;
                            int gx = chunkX * 16 + lx;
                            int gz = chunkZ * 16 + lz;
                            int gy = yc * NCELL_H + y;

                            float temp = mTemp[lx * 16 + lz];
                            unsigned char id;
                            if (val > 0)        id = BLOCK_STONE;
                            else if (gy < 64)   id = (temp < 0.38f && gy >= 63) ? BLOCK_ICE : BLOCK_CALM_WATER;
                            else                id = BLOCK_AIR;

                            blockPut(w, gx, gy, gz, id);

                            val += vala;
                        }
                        _s0 += _s0a;
                        _s1 += _s1a;
                    }

                    s0 += s0a; s1 += s1a; s2 += s2a; s3 += s3a;
                }
            }
        }
    }
}

static const int kSkySea[2]   = { 96, 48 };
static const int kSkyShift[2] = { 32, -16 };
static const float SKY_BOTTOM_DEPTH = 20.0f;
static const int SKY_ORE_DEPTH = 24;

static inline float skyDensity(const float* buffer, int lx, int yy, int lz) {
    if (yy < 0) return 1.0f;
    if (yy >= MCPE_DEPTH) return -1.0f;
    const int ySize = MCPE_DEPTH / NCELL_H + 1, zSize = 16 / NCELL_W + 1;
    const int xc = lx / NCELL_W, zc = lz / NCELL_W, yc = yy / NCELL_H;
    const float fx = (float)(lx % NCELL_W) / NCELL_W;
    const float fz = (float)(lz % NCELL_W) / NCELL_W;
    const float fy = (float)(yy % NCELL_H) / NCELL_H;
    #define SKY_AT(X, Z, Y) buffer[((xc + (X)) * zSize + (zc + (Z))) * ySize + (yc + (Y))]
    const float c00 = SKY_AT(0, 0, 0) + (SKY_AT(0, 0, 1) - SKY_AT(0, 0, 0)) * fy;
    const float c01 = SKY_AT(0, 1, 0) + (SKY_AT(0, 1, 1) - SKY_AT(0, 1, 0)) * fy;
    const float c10 = SKY_AT(1, 0, 0) + (SKY_AT(1, 0, 1) - SKY_AT(1, 0, 0)) * fy;
    const float c11 = SKY_AT(1, 1, 0) + (SKY_AT(1, 1, 1) - SKY_AT(1, 1, 0)) * fy;
    #undef SKY_AT
    const float c0 = c00 + (c10 - c00) * fx;
    const float c1 = c01 + (c11 - c01) * fx;
    return c0 + (c1 - c0) * fz;
}

void McpeGen::prepareSkyChunk(World* w, int chunkX, int chunkZ) {
    PerlinNoise* bottomNoise[2] = { &skyBottom0, &skyBottom1 };
    for (int lx = 0; lx < 16; lx++)
    for (int lz = 0; lz < 16; lz++) {
        const int gx = chunkX * 16 + lx, gz = chunkZ * 16 + lz;
        unsigned char col[WORLD_H];
        for (int y = 0; y < WORLD_H; y++) col[y] = BLOCK_AIR;

#if WORLD_SIZE_CHUNKS
        float ex = fabsf((float)gx / (float)(WORLD_W - 1) - 0.5f) * 2.0f;
        float ez = fabsf((float)gz / (float)(WORLD_D - 1) - 0.5f) * 2.0f;
        float edge = ex > ez ? ex : ez;
        if (edge > 1.0f) edge = 1.0f;
        edge = edge * edge * edge;
#else
        // Infinite world: there is no edge, so the islands never taper off.
        const float edge = 0.0f;
#endif

        for (int L = 0; L < 2; L++) {

            const float n = bottomNoise[L]->getValue(gx * 2.3f, gz * 2.3f) / 24.0f;
            float bottom = sqrtf(fabsf(n)) * (n < 0 ? -1.0f : 1.0f) * SKY_BOTTOM_DEPTH + kSkySea[L];
            bottom = bottom * (1.0f - edge) + edge * WORLD_H;
            if (bottom > kSkySea[L]) continue;
            int y0 = (int)bottom;
            if (y0 < 0) y0 = 0;
            for (int y = y0; y < WORLD_H; y++) {
                if (col[y] != BLOCK_AIR) continue;
                if (skyDensity(buffer, lx, y - kSkyShift[L], lz) > 0.0f) col[y] = BLOCK_STONE;
            }
        }
        blockColumnPut(w, gx, gz, col);
    }
}

static const int SKY_LAVA_ODDS = 12;
static int g_skyLavaLakes = 0;
static int g_skyWaterLakes = 0;

static bool skyLiquidIn(World* w, int x, int z, bool lava) {
    for (int xx = x - 8; xx < x + 8; xx++)
    for (int zz = z - 8; zz < z + 8; zz++)
    for (int y = 0; y < WORLD_H; y++) {
        const unsigned char b = worldBlock(w, xx, y, zz);
        if (lava ? isLavaId(b) : isWaterId(b)) return true;
    }
    return false;
}

void McpeGen::buildSurfacesChunk(World* w, int chunkX, int chunkZ) {
    const int waterHeight = 64;
    int xOffs = chunkX, zOffs = chunkZ;
    random.setSeed((long)(xOffs * 341872712l + zOffs * 132899541l));
    float s = 1 / 32.0f;
    perlinNoise2.getRegion(sandBuffer,   (float)(xOffs * 16), (float)(zOffs * 16), 0, 16, 16, 1, s,     s,     1);
    perlinNoise2.getRegion(gravelBuffer, (float)(xOffs * 16), 109.01340f, (float)(zOffs * 16), 16, 1, 16, s,     1,     s);
    perlinNoise3.getRegion(depthBuffer,  (float)(xOffs * 16), (float)(zOffs * 16), 0, 16, 16, 1, s * 2, s * 2, s * 2);

    for (int x = 0; x < 16; x++) {
        for (int z = 0; z < 16; z++) {
            float temp = 1;

            BiomeId biome = classifyBiome(mTemp[z + x * 16], mDownfall[z + x * 16]);
            unsigned char bTop, bMat;
            biomeSurface(biome, &bTop, &bMat);

            bool sand   = (sandBuffer[z + x * 16]   + random.nextFloat() * 0.2f) > 0;
            bool gravel = (gravelBuffer[z + x * 16] + random.nextFloat() * 0.2f) > 3;
            int  runDepth = (int)(depthBuffer[z + x * 16] / 3 + 3 + random.nextFloat() * 0.25f);

            int run = -1;
            unsigned char top = bTop;
            unsigned char material = bMat;

            int gx = chunkX * 16 + x, gz = chunkZ * 16 + z;

            unsigned char col[WORLD_H];
            blockColumnGet(w, gx, gz, col);
            for (int y = 127; y >= 0; y--) {
                unsigned char* cell = &col[y];

                if (y <= random.nextInt(5) && !mSky) {
                    *cell = BLOCK_BEDROCK;
                } else {
                    unsigned char old = *cell;
                    if (old == BLOCK_AIR) {
                        run = -1;
                    } else if (old == BLOCK_STONE) {
                        if (run == -1) {
                            if (runDepth <= 0) {
                                top = BLOCK_AIR;
                                material = BLOCK_STONE;
                            } else if (mSky) {

                                top = bTop; material = bMat;
                            } else if (y >= waterHeight - 4 && y <= waterHeight + 1) {
                                top = bTop; material = bMat;
                                if (gravel) { top = BLOCK_AIR;  material = BLOCK_GRAVEL; }
                                if (sand)   { top = BLOCK_SAND; material = BLOCK_SAND; }
                            }
                            if (y < waterHeight && top == BLOCK_AIR && !mSky) {
                                top = (temp < 0.15f) ? BLOCK_ICE : BLOCK_CALM_WATER;
                            }
                            run = runDepth;
                            *cell = (y >= waterHeight - 1 || mSky) ? top : material;
                        } else if (run > 0) {
                            run--;
                            *cell = material;
                            if (run == 0 && material == BLOCK_SAND) {
                                run = random.nextInt(4);
                                material = BLOCK_SANDSTONE;
                            }
                        }
                    }
                }
            }
            blockColumnPut(w, gx, gz, col);
        }
    }
}

static int      g_genMask = 0;

bool McpeGen::postProcessPhase(World* w, int chunkX, int chunkZ, int phase) {
    int xo = chunkX * 16, zo = chunkZ * 16;
    switch (phase) {
    case 0: {
    computeBiome(chunkX, chunkZ);
    mPhaseBiome = (int)classifyBiome(mTemp[8 * 16 + 8], mDownfall[8 * 16 + 8]);

    random.setSeed(worldSeed);
    int xScale = random.nextInt() / 2 * 2 + 1;
    int zScale = random.nextInt() / 2 * 2 + 1;
    unsigned int h = (unsigned int)chunkX * (unsigned int)xScale + (unsigned int)chunkZ * (unsigned int)zScale;
    random.setSeed((long)(int)(h ^ (unsigned int)worldSeed));

    if (mSky && random.nextInt(4) == 0) {
        int x = xo+random.nextInt(16)+8, y = random.nextInt(128), z = zo+random.nextInt(16)+8;
        lakeFeature(w, random, x, y, z, BLOCK_CALM_WATER);
        if (skyLiquidIn(w, x, z, false)) g_skyWaterLakes++;
    }

    if (mSky && random.nextInt(SKY_LAVA_ODDS) == 0) {
        int x = xo+random.nextInt(16)+8, y = random.nextInt(128), z = zo+random.nextInt(16)+8;
        lakeFeature(w, random, x, y, z, BLOCK_CALM_LAVA);
        if (skyLiquidIn(w, x, z, true)) g_skyLavaLakes++;
    }

    for (int i = 0; i < 10; i++) {
        int x = xo + random.nextInt(16), y = random.nextInt(128), z = zo + random.nextInt(16);
        clayFeature(w, random, x, y, z);
    }
    return false; }

    case 1: {

    auto oreY = [&](int y) -> int {
        if (!mSky) return y;
        const int layer = random.nextInt(2);
        return kSkySea[layer] - SKY_ORE_DEPTH + y * SKY_ORE_DEPTH / 64;
    };
    for (int i = 0; i < 20; i++) { int x = xo + random.nextInt(16), y = oreY(random.nextInt(128)), z = zo + random.nextInt(16); oreFeature(w, random, x, y, z, BLOCK_DIRT, 32); }
    for (int i = 0; i < 10; i++) { int x = xo + random.nextInt(16), y = oreY(random.nextInt(128)), z = zo + random.nextInt(16); oreFeature(w, random, x, y, z, BLOCK_GRAVEL, 32); }
    for (int i = 0; i < 20; i++) { int x = xo + random.nextInt(16), y = oreY(random.nextInt(128)), z = zo + random.nextInt(16); oreFeature(w, random, x, y, z, BLOCK_ORE_COAL, 16); }
    for (int i = 0; i < 20; i++) { int x = xo + random.nextInt(16), y = oreY(random.nextInt(64)), z = zo + random.nextInt(16); oreFeature(w, random, x, y, z, BLOCK_ORE_IRON, 8); }
    for (int i = 0; i < 2; i++) { int x = xo + random.nextInt(16), y = oreY(random.nextInt(32)), z = zo + random.nextInt(16); oreFeature(w, random, x, y, z, BLOCK_ORE_GOLD, 8); }
    for (int i = 0; i < 8; i++) { int x = xo + random.nextInt(16), y = oreY(random.nextInt(16)), z = zo + random.nextInt(16); oreFeature(w, random, x, y, z, BLOCK_ORE_REDSTONE, 7); }
    for (int i = 0; i < 1; i++) { int x = xo + random.nextInt(16), y = oreY(random.nextInt(16)), z = zo + random.nextInt(16); oreFeature(w, random, x, y, z, BLOCK_ORE_DIAMOND, 7); }
    for (int i = 0; i < 1; i++) { int x = xo + random.nextInt(16), y = oreY(random.nextInt(16) + random.nextInt(16)), z = zo + random.nextInt(16); oreFeature(w, random, x, y, z, BLOCK_ORE_LAPIS, 6); }

    return false; }

    case 2: {
    BiomeId biome = (BiomeId)mPhaseBiome;

    // Villages go down before the trees so trees grow around the houses rather
    // than being cut through by them. Own Random: the decoration sequence below
    // is unchanged.
    if (!mSky) villageCell(w, chunkX, chunkZ);
    if (!mSky) strongholdCell(w, worldSeed, chunkX, chunkZ);
    if (!mSky) templeCell(w, chunkX, chunkZ);
    // Java lays a herd down with 1 in 10 new chunks (its "creature
    // probability"): that is where nearly all the animals of a world come
    // from. Own Random, so the decoration below stays as it was.
    if (!mSky && g_dimension == DIM_OVERWORLD) {
        Random ar((long)(worldSeed ^ (chunkX * 341873128712L + chunkZ * 132897987541L) ^ 0x414E494DL));
        if (biome != B_DESERT && ar.nextInt(10) == 0) {
            int kind, n;
            const int roll = ar.nextInt(48);
            if (biome == B_TAIGA && roll < 10)                         { kind = EntityTypes::IdWolf; n = 2 + ar.nextInt(3); }
            else if ((biome == B_PLAINS || biome == B_SAVANNA) && roll < 8) { kind = biome == B_PLAINS && ar.nextInt(5) == 0 ? EntityTypes::IdDonkey : EntityTypes::IdHorse; n = 2 + ar.nextInt(4); }
            else if (biome == B_RAIN && roll < 8)                      { kind = EntityTypes::IdOcelot; n = 1 + ar.nextInt(2); }
            else {
                const int r2 = ar.nextInt(40);   // sheep 12, pig 10, chicken 10, cow 8
                kind = r2 < 12 ? EntityTypes::IdSheep : r2 < 22 ? EntityTypes::IdPig : r2 < 32 ? EntityTypes::IdChicken : EntityTypes::IdCow;
                n = 4;
            }
            const int x0 = xo + ar.nextInt(16), z0 = zo + ar.nextInt(16);
            for (int i = 0; i < n; i++) {
                int x = x0 + ar.nextInt(5) - ar.nextInt(5), z = z0 + ar.nextInt(5) - ar.nextInt(5);
                if (x < xo) x = xo; if (x > xo + 15) x = xo + 15;
                if (z < zo) z = zo; if (z > zo + 15) z = zo + 15;
                villageQueueSpawn(VL_WILD, kind, x, 0, z);
            }
        }
    }

    float fss = 0.5f;
    int oFor = (int)((forestNoise.getValue(xo * fss, zo * fss) / 8 + random.nextFloat() * 4 + 4) / 3);
    int forests = 0;
    if (random.nextInt(10) == 0) forests += 1;
    if (biome == B_FOREST)   forests += oFor + 2;
    if (biome == B_RAIN)     forests += oFor + 2;
    if (biome == B_SEASONAL) forests += oFor + 1;
    if (biome == B_TAIGA)    forests += oFor + 1;
    if (biome == B_SWAMP)    forests += 3;
    if (biome == B_DESERT)   forests -= 20;
    if (biome == B_TUNDRA)   forests -= 20;
    if (biome == B_PLAINS)   forests -= 20;
    for (int i = 0; i < forests; i++) {
        int tx = xo + random.nextInt(16) + 8, tz = zo + random.nextInt(16) + 8;
        int ty = heightmapAt(w, tx, tz);

        if (biome == B_TAIGA) {
            if (random.nextInt(3) == 0) treePine(w, random, tx, ty, tz);
            else                        treeSpruce(w, random, tx, ty, tz);
        } else if (biome == B_FOREST) {
            if (random.nextInt(5) == 0) treeBirch(w, random, tx, ty, tz);
            else { random.nextInt(3); treeOak(w, random, tx, ty, tz); }
        } else if (biome == B_RAIN) {
            random.nextInt(3);
            treeOak(w, random, tx, ty, tz);
        } else if (biome == B_SWAMP) {
            treeSwamp(w, random, tx, ty, tz);
        } else {
            random.nextInt(10);
            treeOak(w, random, tx, ty, tz);
        }
    }

    return false; }

    case 3: {
    BiomeId biome = (BiomeId)mPhaseBiome;

    for (int i = 0; i < 2; i++) { int x = xo + random.nextInt(16) + 8, y = random.nextInt(128), z = zo + random.nextInt(16) + 8; flowerFeature(w, random, x, y, z, BLOCK_FLOWER); }
    if (random.nextInt(2) == 0) { int x = xo + random.nextInt(16) + 8, y = random.nextInt(128), z = zo + random.nextInt(16) + 8; flowerFeature(w, random, x, y, z, BLOCK_ROSE); }

    const bool extraVeg = genFeatureEnabled(g_genMask, GEN_FEATURE_VEGETATION);
    int grasses = extraVeg ? ((biome == B_PLAINS) ? 10 : (biome == B_FOREST) ? 2 : 1) : 0;
    for (int i = 0; i < grasses; i++) { int x = xo + random.nextInt(16) + 8, y = random.nextInt(128), z = zo + random.nextInt(16) + 8; tallGrassFeature(w, random, x, y, z, TG_TALL_GRASS); }

    int deadBushes = extraVeg ? ((biome == B_DESERT) ? 2 : (biome == B_SWAMP) ? 1 : 0) : 0;
    for (int i = 0; i < deadBushes; i++) { int x = xo + random.nextInt(16) + 8, y = random.nextInt(128), z = zo + random.nextInt(16) + 8; deadBushFeature(w, random, x, y, z); }

    if (random.nextInt(4) == 0) { int x = xo + random.nextInt(16) + 8, y = random.nextInt(128), z = zo + random.nextInt(16) + 8; mushroomFeature(w, random, x, y, z, BLOCK_MUSHROOM_BROWN); }
    if (random.nextInt(8) == 0) { int x = xo + random.nextInt(16) + 8, y = random.nextInt(128), z = zo + random.nextInt(16) + 8; mushroomFeature(w, random, x, y, z, BLOCK_MUSHROOM_RED); }

    for (int i = 0; i < 10; i++) { int x = xo + random.nextInt(16) + 8, y = random.nextInt(128), z = zo + random.nextInt(16) + 8; reedsFeature(w, random, x, y, z); }

    #define PUMPKIN_PATCH_ODDS 96
    if (extraVeg && random.nextInt(PUMPKIN_PATCH_ODDS) == 0) { int x = xo + random.nextInt(16) + 8, y = random.nextInt(128), z = zo + random.nextInt(16) + 8; pumpkinFeature(w, random, x, y, z); }

    if (biome == B_SWAMP) {
        // swamps: more mushrooms, and shallow ponds sunk into the low grass
        if (random.nextInt(2) == 0) { int x = xo + random.nextInt(16) + 8, y = random.nextInt(128), z = zo + random.nextInt(16) + 8; mushroomFeature(w, random, x, y, z, BLOCK_MUSHROOM_BROWN); }
        if (random.nextInt(4) == 0) { int x = xo + random.nextInt(16) + 8, y = random.nextInt(128), z = zo + random.nextInt(16) + 8; mushroomFeature(w, random, x, y, z, BLOCK_MUSHROOM_RED); }
        for (int i = 0; i < 10; i++) {
            int px = xo + random.nextInt(16) + 8, pz = zo + random.nextInt(16) + 8;
            for (int k = 0; k < 5; k++) {
                const int x = px + random.nextInt(3) - 1, z = pz + random.nextInt(3) - 1;
                const int y = heightmapAt(w, x, z) - 1;
                if (y < 61 || y > 65 || worldBlock(w, x, y, z) != BLOCK_GRASS) continue;
                if (worldBlock(w, x, y + 1, z) != BLOCK_AIR) continue;
                bool walled = true;
                static const int N4[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
                for (int n = 0; n < 4 && walled; n++) {
                    const unsigned char b = worldBlock(w, x + N4[n][0], y, z + N4[n][1]);
                    walled = isWaterId(b) || (b != BLOCK_AIR && b != BLOCK_LEAVES);
                }
                if (!walled || !isSolidGen(worldBlock(w, x, y - 1, z))) continue;
                setBlock(w, x, y, z, BLOCK_CALM_WATER);
            }
        }
    }

    int cacti = (biome == B_DESERT) ? 5 : 0;
    for (int i = 0; i < cacti; i++) { int x = xo + random.nextInt(16) + 8, y = random.nextInt(128), z = zo + random.nextInt(16) + 8; cactusFeature(w, random, x, y, z); }

    return false; }

    case 4: {

    if (mSky) return false;

    #define SPRING_WATER_TRIES 50
    #define SPRING_LAVA_TRIES  20
    for (int i = 0; i < SPRING_WATER_TRIES; i++) {
        int x = xo + random.nextInt(16) + 8, y = random.nextInt(random.nextInt(120) + 8), z = zo + random.nextInt(16) + 8;
        springFeature(w, x, y, z, BLOCK_WATER);
    }
    for (int i = 0; i < SPRING_LAVA_TRIES; i++) {
        int x = xo + random.nextInt(16) + 8, y = random.nextInt(random.nextInt(random.nextInt(112) + 8) + 8), z = zo + random.nextInt(16) + 8;
        springFeature(w, x, y, z, BLOCK_LAVA);
    }

    return false; }

    default: {

    snowCap(w, chunkX, chunkZ, mTemp);
    return true; }
    }
}

static McpeGen* g_gen = 0;
static long     g_genSeed = 0;

static void skyGuaranteeLake(World* w, Random& rnd, bool lava) {
    for (int attempt = 0; attempt < 256; attempt++) {
        const int r = 8 + attempt;
        const int x = WORLD_W / 2 + rnd.nextInt(2 * r + 1) - r;
        const int z = WORLD_D / 2 + rnd.nextInt(2 * r + 1) - r;
        if (x < 8 || z < 8 || x >= WORLD_W - 8 || z >= WORLD_D - 8) continue;
        int top = WORLD_H - 1;
        while (top > 0 && worldBlock(w, x, top, z) == BLOCK_AIR) top--;
        if (top <= 4 || !isSolidGen(worldBlock(w, x, top, z))) continue;
        lakeFeature(w, rnd, x, top + 1, z, lava ? BLOCK_CALM_LAVA : BLOCK_CALM_WATER);
        if (skyLiquidIn(w, x, z, lava)) return;
    }
}

void worldGuaranteeSkyLiquids(World* w, long seed) {
    Random rnd((long)((unsigned int)seed * 31337u));
    if (g_skyWaterLakes == 0) skyGuaranteeLake(w, rnd, false);
    if (g_skyLavaLakes == 0)  skyGuaranteeLake(w, rnd, true);
}

void worldGenInit(long seed, int genMask) {
    g_skyLavaLakes = 0;
    g_skyWaterLakes = 0;
    if (g_gen && g_genSeed == seed) { g_genMask = genMask; return; }
    { extern void biomeTintReset(); biomeTintReset(); }
    worldGenFree();
    g_gen = new (std::nothrow) McpeGen(seed);
    g_genSeed = seed;
    g_genMask = genMask;
#ifdef VILLAGE_DEBUG
    if (g_gen) g_gen->villageDebugDump();
#endif
}

long worldGenSeed() { return g_genSeed; }

// Climate at one column, the same sums as McpeGen::computeBiome, into private
// buffers so a chunk being generated keeps its own arrays.
static bool climateAt(int x, int z, float* outT, float* outD) {
    if (!g_gen) return false;
    float bt[4], bd[4], bn[4], bz[4];   // local: the mesher calls this off the gen thread
    g_gen->temperatureMap.getRegion(bt, x, z, 1, 1, BIOME_TEMP_SCALE, BIOME_TEMP_SCALE, 0.25f);
    g_gen->downfallMap.getRegion(bd, x, z, 1, 1, BIOME_DOWN_SCALE, BIOME_DOWN_SCALE, 0.3333f);
    g_gen->noiseMap.getRegion(bn, x, z, 1, 1, BIOME_NOISE_SCALE, BIOME_NOISE_SCALE, 0.588f);
    const float noise = bn[0] * 1.1f + 0.5f;
    float t = (bt[0] * 0.15f + 0.7f) * 0.99f + noise * 0.01f;
    float d = (bd[0] * 0.15f + 0.5f) * 0.998f + noise * 0.002f;
    t = 1 - ((1 - t) * (1 - t));
    if (t < 0) t = 0;
    if (d < 0) d = 0;
    if (t > 1) t = 1;
    if (d > 1) d = 1;
    g_gen->desertMap.getRegion(bz, x, z, 1, 1, GREAT_DESERT_SCALE, GREAT_DESERT_SCALE, 0.5f);
    applyGreatDesert(bz[0], t, d);
    *outT = t; *outD = d;
    return true;
}

int worldBiomeAt(int x, int z) {
    float t, d;
    if (!climateAt(x, z, &t, &d)) return -1;
    return (int)classifyBiome(t, d);
}

float swampWeight(float t, float dt) {
    // classifyBiome: swamp when d * t > 0.42 and t < 0.80
    float a = (dt - 0.40f) / 0.06f, b = (0.82f - t) / 0.06f;
    if (a < 0) a = 0; if (a > 1) a = 1;
    if (b < 0) b = 0; if (b > 1) b = 1;
    return a * b;
}

float worldSwampWeight(int x, int z) {
    float t, d;
    if (!climateAt(x, z, &t, &d)) return 0.0f;
    return swampWeight(t, d * t);
}

#ifdef AUTOSTART_WORLD
// Test builds: raw climate (temperature, downfall) at the centre of every
// chunk in an 80 x 80 chunk square, at two biome zooms, for tuning the biome
// table offline.
void biomeClimateDump() {
    if (!g_gen) return;
    FILE* f = fopen("climate.txt", "w");
    if (!f) return;
    static float bt[4], bd[4], bn[4];
    const float zooms[2] = { 2.0f, 1.0f };
    for (int zi = 0; zi < 2; zi++)
        for (int cz = -40; cz < 40; cz++)
            for (int cx = -40; cx < 40; cx++) {
                const int x = cx * 16 + 8, z = cz * 16 + 8;
                const float zm = zooms[zi];
                g_gen->temperatureMap.getRegion(bt, x, z, 1, 1, zm / 80.0f, zm / 80.0f, 0.25f);
                g_gen->downfallMap.getRegion(bd, x, z, 1, 1, zm / 40.0f, zm / 40.0f, 0.3333f);
                g_gen->noiseMap.getRegion(bn, x, z, 1, 1, 0.25f, 0.25f, 0.588f);
                float noise = bn[0] * 1.1f + 0.5f;
                float temperature = (bt[0] * 0.15f + 0.7f) * 0.99f + noise * 0.01f;
                float downfall = (bd[0] * 0.15f + 0.5f) * 0.998f + noise * 0.002f;
                temperature = 1 - ((1 - temperature) * (1 - temperature));
                if (temperature < 0) temperature = 0;
                if (downfall < 0) downfall = 0;
                if (temperature > 1) temperature = 1;
                if (downfall > 1) downfall = 1;
                fprintf(f, "%d %d %d %.4f %.4f\n", zi, cx, cz, temperature, downfall);
            }
    fclose(f);
}
#endif

void worldGenFree() {
    delete g_gen; g_gen = 0;
}

void chunkGenerateTerrain(World* w, int cx, int cz) {
    if (!g_gen) return;

    g_gen->random.setSeed((long)(int)((unsigned int)cx * 341872712u + (unsigned int)cz * 132899541u));
    if (g_dimension == DIM_NETHER) { g_gen->netherChunk(w, cx, cz); return; }
    if (g_dimension == DIM_END)    { g_gen->endChunk(w, cx, cz); return; }
    g_gen->mSky = activeLevelSource().floatingIslands();
    g_gen->computeBiome(cx, cz);
    g_gen->prepareChunk(w, cx, cz);
    g_gen->buildSurfacesChunk(w, cx, cz);

    if (genFeatureEnabled(g_genMask, GEN_FEATURE_CAVES) &&
        activeLevelSource().genFeatureAllowed(GEN_FEATURE_CAVES)) caveFeature(w, g_genSeed, cx, cz);
}

bool chunkPostProcessPhase(World* w, int cx, int cz, int phase) {
    if (!g_gen) return true;
    if (g_dimension == DIM_NETHER) return g_gen->netherPost(w, cx, cz, phase);
    if (g_dimension == DIM_END)    return true;
    g_gen->mSky = activeLevelSource().floatingIslands();
    return g_gen->postProcessPhase(w, cx, cz, phase);
}

void worldGenerateMCPE(World* w, long seed, int genMask) {
    worldGenInit(seed, genMask);
    worldGenerateWindow(w);
}

// Some new worlds start in a desert: one seed in four looks outward from the
// usual start for a desert chunk on dry land and centres the first window on it.
static bool findDesertStart(int* outCx, int* outCz) {
    if (!g_gen || g_dimension != DIM_OVERWORLD || activeLevelSource().floatingIslands() ||
        activeLevelSource().skyblock()) return false;
    const unsigned int h = (unsigned int)g_genSeed * 2654435761u ^ 0x44455354u;
    if ((h >> 7) % 4u != 0u) return false;
    const int c0 = WORLD_CHUNKS_X / 2;
    for (int r = 0; r <= 96; r += 4)
        for (int dz = -r; dz <= r; dz += 4)
            for (int dx = -r; dx <= r; dx += 4) {
                if (dx != -r && dx != r && dz != -r && dz != r) continue;
                const int cx = c0 + dx, cz = c0 + dz;
                g_gen->computeBiome(cx, cz);
                if (classifyBiome(g_gen->mTemp[8 * 16 + 8], g_gen->mDownfall[8 * 16 + 8]) != B_DESERT) continue;
                // MCPE has no ocean biome: want land around the centre
                const float* g = g_gen->getHeights(cx * 4, 0, cz * 4, 5, 17, 5);
                int solid = 0;
                for (int xx = 0; xx < 5; xx++)
                    for (int zz = 0; zz < 5; zz++)
                        if (g[(xx * 5 + zz) * 17 + 8] > 0) solid++;
                if (solid < 22) continue;
                *outCx = cx; *outCz = cz;
                return true;
            }
    return false;
}

void worldGenerateWindow(World* w) {

    const int side = worldFitsInWindow(w) ? WORLD_SIZE_CHUNKS : WORLD_CHUNKS_X;
    int ocx = 0, ocz = 0;
    int dcx, dcz;
    if (!worldFitsInWindow(w) && findDesertStart(&dcx, &dcz)) {
        ocx = dcx - side / 2; ocz = dcz - side / 2;
        extern int g_startCx, g_startCz;
        g_startCx = dcx; g_startCz = dcz;
    }
    int totalChunks = side * side;
    int doneChunks = 0;
    for (int cz = ocz; cz < ocz + side; cz++)
    for (int cx = ocx; cx < ocx + side; cx++) {
        worldGetChunk(w, cx, cz);
        doneChunks++;
        g_terrainProgress = (doneChunks * 50) / totalChunks;

        sceKernelDelayThread(100);
    }
}
