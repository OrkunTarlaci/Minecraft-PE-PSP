// Villages for the Old world type.
//
// MCPE 0.6.1 had no structures, so this is an original, compact take on the
// idea that fits this engine's streaming world:
//
//  * The world is cut into REGION x REGION-chunk regions. A hash of the seed and
//    the region decides whether it holds a village, where its centre cell is and
//    how big it is (radius 2 or 3 cells). The centre's biome must be open land
//    (plains, savanna, shrubland or desert) or the region stays empty.
//
//  * A village is a grid of 16x16 "cells", one per decoration (populate) area.
//    Chunk (cx,cz) populates the blocks [cx*16+8, cx*16+24) on both axes, and the
//    engine only runs it once that chunk and its +x/+z neighbours are resident.
//    Every block a cell writes lies inside its own populate area, so a village
//    builds piece by piece as the player streams the chunks in, always against
//    real, loaded terrain, and comes out the same on every visit and every PSP.
//
//  * Inside a cell: a 2-wide road along its west and north edges (together they
//    form the street grid), and one building or yard in local x,z 3..15 with its
//    door facing the north road. The centre cell holds the well.
//
// Everything is drawn with its own hash-seeded Random, so terrain decoration
// (trees, ores, flowers) keeps exactly the sequence it had before villages.

#include "world/entity/entity_types.h"
#include <math.h>
#include "world/level/levelgen/mcpegen_internal.h"
#include "world/level/levelgen/features.h"
#include "world/level/levelgen/biome.h"
#include "world/level/levelgen/Random.h"
#include "world/level/world.h"
#include "world/entity/npc/village_life.h"

#include <string.h>

namespace {

const int REGION       = 16;   // chunks per village region side
const int VILLAGE_PCT  = 90;   // chance a region gets a village (before the biome check)
const int MAX_SLOPE    = 6;    // max height spread under a building footprint

inline int floorDiv(int a, int b) { return a >= 0 ? a / b : -((-a + b - 1) / b); }

inline unsigned int vhash(long seed, int a, int b, unsigned int salt) {
    unsigned int h = (unsigned int)seed * 0x9E3779B1u;
    h ^= (unsigned int)a * 0x85EBCA77u;
    h ^= (unsigned int)b * 0xC2B2AE3Du;
    h ^= salt * 0x27D4EB2Fu;
    h ^= h >> 15; h *= 0x2C1B3C6Du;
    h ^= h >> 12; h *= 0x297A2D39u;
    h ^= h >> 15;
    return h;
}

struct Village {
    bool exists;
    int  vcx, vcz;   // centre cell (= chunk coords of its populate area)
    int  r;          // radius in cells
    bool desert;
};

struct Mats {
    unsigned char found, wall, frame, frameData, floor, path, slab, slabData, stairs;
};

const Mats kPlains = { BLOCK_COBBLESTONE, BLOCK_PLANKS, BLOCK_LOG, 0, BLOCK_PLANKS,
                       BLOCK_GRAVEL, BLOCK_WOOD_SLAB, 0, BLOCK_STAIRS_COBBLESTONE };
const Mats kDesert = { BLOCK_SANDSTONE, BLOCK_SANDSTONE, BLOCK_SANDSTONE, 2, BLOCK_SANDSTONE,
                       BLOCK_SANDSTONE, BLOCK_SLAB, 1, BLOCK_STAIRS_SANDSTONE };

// Region lookups repeat for every cell of a village; keep the last few.
struct RegionCache { bool valid; long seed; int rx, rz; Village v; };
RegionCache s_cache[4];
int s_cacheNext = 0;

bool openBiome(BiomeId b) {
    return b == B_PLAINS || b == B_SAVANNA || b == B_SHRUB || b == B_DESERT;
}

// Builder: local coordinates relative to an origin; every write is clipped to
// the populate area of the cell being decorated.
struct Build {
    World* w;
    int ox, oy, oz;            // origin (world)
    int ax0, az0;              // populate area min corner (inclusive), size 16
    bool in(int x, int z) const { return x >= ax0 && z >= az0 && x < ax0 + 16 && z < az0 + 16; }
    void set(int x, int y, int z, unsigned char id, unsigned char d = 0) const {
        const int wx = ox + x, wz = oz + z;
        if (!in(wx, wz)) return;
        setBlock(w, wx, oy + y, wz, id, d);
    }
    unsigned char get(int x, int y, int z) const { return worldBlock(w, ox + x, oy + y, oz + z); }
    void fill(int x0, int y0, int z0, int x1, int y1, int z1, unsigned char id, unsigned char d = 0) const {
        for (int y = y0; y <= y1; y++)
            for (int z = z0; z <= z1; z++)
                for (int x = x0; x <= x1; x++) set(x, y, z, id, d);
    }
};

bool clutter(unsigned char b) {
    return b == BLOCK_LOG || isLeaf(b) || b == BLOCK_TALLGRASS || b == BLOCK_FLOWER ||
           b == BLOCK_ROSE || b == BLOCK_MUSHROOM_BROWN || b == BLOCK_MUSHROOM_RED ||
           b == BLOCK_TOPSNOW || b == BLOCK_CACTUS || b == BLOCK_REEDS || b == BLOCK_PUMPKIN ||
           b == BLOCK_SAPLING;
}

// Levels a W x D footprint at local (0,0)-(W-1,D-1): foundation under it down
// to the ground, air (and no trees) above it. y=0 is the first air layer; the
// floor sits at y=-1.
void prepareSite(const Build& b, int W, int D, int height, const Mats& m) {
    for (int z = -1; z <= D; z++)
        for (int x = -1; x <= W; x++) {
            const bool inside = x >= 0 && z >= 0 && x < W && z < D;
            for (int y = 0; y <= height + 8; y++) {
                const unsigned char c = b.get(x, y, z);
                if (c == BLOCK_AIR) continue;
                if (inside || clutter(c)) b.set(x, y, z, BLOCK_AIR);
            }
            if (!inside) continue;
            // foundation: fill down until real ground
            for (int y = -1; y >= -12; y--) {
                const unsigned char c = b.get(x, y, z);
                if (y < -1 && isSolidGen(c) && !clutter(c)) break;
                b.set(x, y, z, y == -1 ? m.floor : m.found);
            }
        }
}

// Walls of a W x D x H box with frame corners, windows and a door gap.
void shell(const Build& b, int W, int D, int H, const Mats& m, int doorX) {
    for (int y = 0; y < H; y++)
        for (int z = 0; z < D; z++)
            for (int x = 0; x < W; x++) {
                const bool edgeX = x == 0 || x == W - 1, edgeZ = z == 0 || z == D - 1;
                if (!edgeX && !edgeZ) continue;
                if (edgeX && edgeZ) { b.set(x, y, z, m.frame, m.frameData); continue; }
                const bool window = y == 1 && ((edgeZ && x % 2 == 0 && x != doorX) ||
                                               (edgeX && z % 2 == 0));
                b.set(x, y, z, window ? BLOCK_GLASS_PANE : m.wall);
            }
    // door (north wall, z = 0)
    b.set(doorX, 0, 0, BLOCK_DOOR_WOOD, 1);
    b.set(doorX, 1, 0, BLOCK_DOOR_WOOD, 8);
}

// Flat roof with a one-block slab overhang.
void roof(const Build& b, int W, int D, int H, const Mats& m) {
    b.fill(0, H, 0, W - 1, H, D - 1, m.frame == BLOCK_LOG ? BLOCK_PLANKS : m.wall);
    for (int z = -1; z <= D; z++)
        for (int x = -1; x <= W; x++)
            if (x < 0 || z < 0 || x >= W || z >= D) b.set(x, H, z, m.slab, m.slabData);
    for (int z = 1; z < D - 1; z++)
        for (int x = 1; x < W - 1; x++) b.set(x, H + 1, z, m.slab, m.slabData);
}

// ---- Classic (pre-1.14 Java) village buildings ---------------------------
// Laid out after the old village pieces, block for block where they are known.
// Local coordinates follow those pieces: y = 0 is the floor layer (our -1),
// z = 0 is the street side, the door is on it.
struct J {
    const Build& b;
    const Mats& m;
    bool desert() const { return m.found == BLOCK_SANDSTONE; }
    void s(int x, int y, int z, unsigned char id, unsigned char d = 0) const { b.set(x, y - 1, z, id, d); }
    void f(int x0, int y0, int z0, int x1, int y1, int z1, unsigned char id, unsigned char d = 0) const {
        b.fill(x0, y0 - 1, z0, x1, y1 - 1, z1, id, d);
    }
    unsigned char cob() const { return m.found; }
    unsigned char pl() const { return desert() ? BLOCK_SANDSTONE : BLOCK_PLANKS; }
    unsigned char pld() const { return desert() ? 2 : 0; }
    unsigned char lg() const { return desert() ? BLOCK_SANDSTONE : BLOCK_LOG; }
    unsigned char lgd() const { return desert() ? 1 : 0; }
    unsigned char ost() const { return desert() ? BLOCK_STAIRS_SANDSTONE : BLOCK_STAIRS_PLANKS; }
    unsigned char cst() const { return desert() ? BLOCK_STAIRS_SANDSTONE : BLOCK_STAIRS_COBBLESTONE; }
    void P(int x0, int y0, int z0, int x1, int y1, int z1) const { f(x0, y0, z0, x1, y1, z1, pl(), pld()); }
    void C(int x0, int y0, int z0, int x1, int y1, int z1) const { f(x0, y0, z0, x1, y1, z1, cob()); }
    void L(int x0, int y0, int z0, int x1, int y1, int z1) const { f(x0, y0, z0, x1, y1, z1, lg(), lgd()); }
    void A(int x0, int y0, int z0, int x1, int y1, int z1) const { f(x0, y0, z0, x1, y1, z1, BLOCK_AIR); }
    // a table: fence with a wooden pressure plate on top
    void table(int x, int y, int z) const {
        s(x, y, z, BLOCK_FENCE);
        s(x, y + 1, z, BLOCK_WOOD_PLATE);
    }
    void door(int x, int y, int z) const { s(x, y, z, BLOCK_DOOR_WOOD, 1); s(x, y + 1, z, BLOCK_DOOR_WOOD, 8); }
    // desert houses: a flat sandstone roof with a slab parapet on the rim
    void flatRoof(int x0, int z0, int x1, int z1, int y) const {
        C(x0, y, z0, x1, y, z1);
        for (int x = x0; x <= x1; x++) { s(x, y + 1, z0, BLOCK_SLAB, 1); s(x, y + 1, z1, BLOCK_SLAB, 1); }
        for (int z = z0 + 1; z < z1; z++) { s(x0, y + 1, z, BLOCK_SLAB, 1); s(x1, y + 1, z, BLOCK_SLAB, 1); }
    }
    // gable roof running along x over z = z0..z1 (stairs rise toward the middle)
    void roofX(int x0, int x1, int y, int z0, int z1) const {
        for (int i = 0; z0 + i <= z1 - i; i++) {
            for (int x = x0; x <= x1; x++) {
                if (z0 + i == z1 - i) { s(x, y + i, z0 + i, pl(), pld()); continue; }
                s(x, y + i, z0 + i, ost(), 2);
                s(x, y + i, z1 - i, ost(), 3);
            }
        }
    }
};

// Small house: cobble corners, plank walls, a flat log-rimmed roof; half of
// them have a fence railing and a ladder up to the roof. No door (as in the
// original).
void smallHouse(const Build& b, const Mats& m, Random& r) {
    prepareSite(b, 5, 5, 6, m);
    J j = { b, m };
    j.C(0, 0, 0, 4, 0, 4);
    j.L(0, 4, 0, 4, 4, 4);
    j.P(1, 4, 1, 3, 4, 3);
    j.C(0, 1, 0, 0, 3, 0); j.C(4, 1, 0, 4, 3, 0); j.C(0, 1, 4, 0, 3, 4); j.C(4, 1, 4, 4, 3, 4);
    j.P(0, 1, 1, 0, 3, 3); j.P(4, 1, 1, 4, 3, 3); j.P(1, 1, 4, 3, 3, 4);
    j.s(0, 2, 2, BLOCK_GLASS_PANE); j.s(2, 2, 4, BLOCK_GLASS_PANE); j.s(4, 2, 2, BLOCK_GLASS_PANE);
    j.P(1, 1, 0, 1, 3, 0); j.P(3, 1, 0, 3, 3, 0); j.P(2, 3, 0, 2, 3, 0);
    j.A(1, 1, 1, 3, 3, 3);
    j.A(2, 1, 0, 2, 2, 0);
    if (r.nextInt(2)) {
        for (int x = 0; x <= 4; x++)
            for (int z = 0; z <= 4; z++)
                if (x == 0 || z == 0 || x == 4 || z == 4) j.s(x, 5, z, BLOCK_FENCE);
        for (int y = 1; y <= 4; y++) j.s(3, y, 3, BLOCK_LADDER, 4);
    }
    j.s(2, 3, 1, BLOCK_TORCH, 3);
}

// Wood hut: 4 x 5, log corners, plank walls on a cobble plinth with a dirt
// floor, a log roof (the middle raised on the taller ones), maybe a table.
void hut(const Build& b, const Mats& m, Random& r) {
    prepareSite(b, 4, 5, 6, m);
    J j = { b, m };
    j.A(1, 1, 1, 2, 4, 3);
    j.C(0, 0, 0, 3, 0, 4);
    j.f(1, 0, 1, 2, 0, 3, j.desert() ? BLOCK_SAND : BLOCK_DIRT);
    if (r.nextInt(2)) j.L(1, 4, 1, 2, 4, 3);
    else { j.L(1, 5, 1, 2, 5, 3); }
    j.L(1, 4, 0, 2, 4, 0); j.L(1, 4, 4, 2, 4, 4); j.L(0, 4, 1, 0, 4, 3); j.L(3, 4, 1, 3, 4, 3);
    j.L(0, 1, 0, 0, 3, 0); j.L(3, 1, 0, 3, 3, 0); j.L(0, 1, 4, 0, 3, 4); j.L(3, 1, 4, 3, 3, 4);
    j.P(0, 1, 1, 0, 3, 3); j.P(3, 1, 1, 3, 3, 3); j.P(1, 1, 0, 2, 3, 0); j.P(1, 1, 4, 2, 3, 4);
    j.s(0, 2, 2, BLOCK_GLASS_PANE); j.s(3, 2, 2, BLOCK_GLASS_PANE);
    const int tx = r.nextInt(3);
    if (tx > 0) j.table(tx, 1, 3);
    j.door(1, 1, 0);
}

// Butcher's shop: 9 x 6 hall under a plank-stair roof, a stone-slab counter,
// table and chairs, and a fenced dirt yard behind with a back door.
void butcher(const Build& b, const Mats& m, Random&) {
    prepareSite(b, 9, 11, 7, m);
    J j = { b, m };
    j.A(1, 1, 1, 7, 4, 4); j.A(2, 1, 6, 8, 4, 10);
    j.f(2, 0, 6, 8, 0, 10, j.desert() ? BLOCK_SAND : BLOCK_GRASS);
    j.s(6, 0, 6, j.cob());
    j.f(2, 1, 6, 2, 1, 10, BLOCK_FENCE); j.f(8, 1, 6, 8, 1, 10, BLOCK_FENCE); j.f(3, 1, 10, 7, 1, 10, BLOCK_FENCE);
    j.P(1, 0, 1, 7, 0, 4);
    j.C(0, 0, 0, 0, 3, 5); j.C(8, 0, 0, 8, 3, 5); j.C(1, 0, 0, 7, 1, 0); j.C(1, 0, 5, 7, 1, 5);
    j.P(1, 2, 0, 7, 3, 0); j.P(1, 2, 5, 7, 3, 5);
    if (j.desert()) j.flatRoof(0, 0, 8, 5, 4);
    else {
        j.P(0, 4, 1, 8, 4, 1); j.P(0, 4, 4, 8, 4, 4); j.P(0, 5, 2, 8, 5, 3);
        j.P(0, 4, 2, 0, 4, 3); j.P(8, 4, 2, 8, 4, 3);
        for (int i = -1; i <= 2; i++)
            for (int x = 0; x <= 8; x++) { j.s(x, 4 + i, i, j.ost(), 2); j.s(x, 4 + i, 5 - i, j.ost(), 3); }
    }
    j.L(0, 2, 1, 0, 2, 1); j.L(0, 2, 4, 0, 2, 4); j.L(8, 2, 1, 8, 2, 1); j.L(8, 2, 4, 8, 2, 4);
    static const int PANES[8][2] = { {0,2}, {0,3}, {8,2}, {8,3} };
    for (int i = 0; i < 4; i++) j.s(PANES[i][0], 2, PANES[i][1], BLOCK_GLASS_PANE);
    j.s(2, 2, 5, BLOCK_GLASS_PANE); j.s(3, 2, 5, BLOCK_GLASS_PANE); j.s(5, 2, 0, BLOCK_GLASS_PANE);
    j.table(2, 1, 3);
    j.s(1, 1, 4, j.pl(), j.pld());
    j.s(2, 1, 4, j.ost(), 3); j.s(1, 1, 3, j.ost(), 1);       // chairs
    j.f(5, 0, 1, 7, 0, 3, BLOCK_DOUBLE_SLAB);                 // counter floor
    j.s(6, 1, 1, BLOCK_DOUBLE_SLAB); j.s(6, 1, 2, BLOCK_DOUBLE_SLAB);
    j.door(2, 1, 0);
    j.s(2, 3, 1, BLOCK_TORCH, 3);
    j.door(6, 1, 5);
    j.s(6, 3, 4, BLOCK_TORCH, 4);
}

// Large house: an L of cobble and planks, the street wing under a roof along
// x and the back wing under one along z.
void bigHouse(const Build& b, const Mats& m, Random& r) {
    prepareSite(b, 9, 11, 8, m);
    J j = { b, m };
    // front wing x 0..8, z 0..5; back wing x 3..8, z 5..10
    j.A(1, 1, 1, 7, 4, 4); j.A(4, 1, 5, 7, 4, 9);
    j.P(1, 0, 1, 7, 0, 4); j.P(4, 0, 5, 7, 0, 9);
    j.C(0, 0, 0, 0, 3, 5); j.C(8, 0, 0, 8, 3, 10); j.C(1, 0, 0, 7, 1, 0);
    j.C(1, 0, 5, 3, 1, 5); j.C(3, 0, 6, 3, 3, 10); j.C(4, 0, 10, 7, 1, 10);
    j.P(1, 2, 0, 7, 3, 0); j.P(1, 2, 5, 2, 3, 5); j.P(4, 2, 10, 7, 3, 10);
    j.L(0, 1, 0, 0, 3, 0); j.L(8, 1, 0, 8, 3, 0); j.L(0, 1, 5, 0, 3, 5); j.L(3, 1, 5, 3, 3, 5);
    j.L(3, 1, 10, 3, 3, 10); j.L(8, 1, 10, 8, 3, 10);
    j.s(3, 2, 5, j.cob());
    // windows
    j.s(5, 2, 0, BLOCK_GLASS_PANE); j.s(6, 2, 0, BLOCK_GLASS_PANE);
    j.s(0, 2, 2, BLOCK_GLASS_PANE); j.s(0, 2, 3, BLOCK_GLASS_PANE);
    j.s(8, 2, 2, BLOCK_GLASS_PANE); j.s(8, 2, 7, BLOCK_GLASS_PANE); j.s(8, 2, 8, BLOCK_GLASS_PANE);
    j.s(3, 2, 7, BLOCK_GLASS_PANE); j.s(3, 2, 8, BLOCK_GLASS_PANE);
    j.s(5, 2, 10, BLOCK_GLASS_PANE); j.s(6, 2, 10, BLOCK_GLASS_PANE);
    j.s(1, 2, 5, BLOCK_GLASS_PANE);
    // roofs: front wing along x (z -1..6), back wing along z (x 2..9)
    if (j.desert()) { j.flatRoof(0, 0, 8, 5, 4); j.flatRoof(3, 5, 8, 10, 4); j.C(4, 5, 5, 7, 5, 5); }
    else {
    for (int i = 0; i <= 3; i++)
        for (int x = -1; x <= 9; x++) {
            j.s(x, 4 + i, -1 + i, j.ost(), 2);
            j.s(x, 4 + i, 6 - i, j.ost(), 3);
            for (int z = i; z <= 5 - i; z++) if (x == 0 || x == 8) j.s(x, 4 + i, z, j.pl(), j.pld());
        }
    for (int i = 0; i <= 3; i++)
        for (int z = 4; z <= 11; z++) {
            if (z < 7 - i) continue;                            // the front roof covers it
            j.s(2 + i, 4 + i, z, j.ost(), 0);
            j.s(9 - i, 4 + i, z, j.ost(), 1);
            if (z == 10) for (int x = 3 + i; x <= 8 - i; x++) j.s(x, 4 + i, z, j.pl(), j.pld());
        }
    }
    // furniture
    j.door(2, 1, 0);
    j.s(1, 1, 1, BLOCK_CRAFTING_TABLE);
    j.table(6, 1, 3); j.s(5, 1, 3, j.ost(), 0); j.s(7, 1, 3, j.ost(), 1);
    j.s(4, 1, 8, BLOCK_BED, 0); j.s(4, 1, 9, BLOCK_BED, 8);
    j.s(7, 1, 9, BLOCK_BOOKSHELF);
    if (r.nextInt(2)) j.s(6, 1, 7, BLOCK_CARPET, (unsigned char)r.nextInt(16));
    j.s(2, 3, 1, BLOCK_TORCH, 3);
    j.s(6, 3, 9, BLOCK_TORCH, 4);
}

// Library: cobble base, plank walls, big windows, a row of bookshelves,
// two tables, a crafting table and a long plank-stair roof.
void library(const Build& b, const Mats& m, Random&) {
    prepareSite(b, 9, 6, 9, m);
    J j = { b, m };
    j.A(1, 1, 1, 7, 5, 4);
    j.C(0, 0, 0, 8, 0, 5);
    if (j.desert()) j.flatRoof(0, 0, 8, 5, 5);
    else {
        j.C(0, 5, 0, 8, 5, 5); j.C(0, 6, 1, 8, 6, 4); j.C(0, 7, 2, 8, 7, 3);
        for (int i = -1; i <= 2; i++)
            for (int x = 0; x <= 8; x++) { j.s(x, 6 + i, i, j.ost(), 2); j.s(x, 6 + i, 5 - i, j.ost(), 3); }
    }
    j.C(0, 1, 0, 0, 1, 5); j.C(1, 1, 5, 8, 1, 5); j.C(8, 1, 0, 8, 1, 4); j.C(2, 1, 0, 7, 1, 0);
    j.C(0, 2, 0, 0, 4, 0); j.C(0, 2, 5, 0, 4, 5); j.C(8, 2, 5, 8, 4, 5); j.C(8, 2, 0, 8, 4, 0);
    j.P(0, 2, 1, 0, 4, 4); j.P(1, 2, 5, 7, 4, 5); j.P(8, 2, 1, 8, 4, 4); j.P(1, 2, 0, 7, 4, 0);
    static const int GP[18][3] = {
        {4,2,0}, {5,2,0}, {6,2,0}, {4,3,0}, {5,3,0}, {6,3,0}, {0,2,2}, {0,2,3}, {0,3,2},
        {0,3,3}, {8,2,2}, {8,2,3}, {8,3,2}, {8,3,3}, {2,2,5}, {3,2,5}, {5,2,5}, {6,2,5} };
    for (int i = 0; i < 18; i++) j.s(GP[i][0], GP[i][1], GP[i][2], BLOCK_GLASS_PANE);
    j.P(1, 4, 1, 7, 4, 1); j.P(1, 4, 4, 7, 4, 4);
    j.f(1, 3, 4, 7, 3, 4, BLOCK_BOOKSHELF);
    j.s(7, 1, 4, j.pl(), j.pld());
    j.s(7, 1, 3, j.ost(), 0);
    for (int x = 3; x <= 6; x++) j.s(x, 1, 4, j.ost(), 3);
    j.table(6, 1, 3); j.table(4, 1, 3);
    j.s(7, 1, 1, BLOCK_CRAFTING_TABLE);
    j.A(1, 1, 0, 1, 2, 0);
    j.door(1, 1, 0);
    j.s(3, 3, 1, BLOCK_TORCH, 3); j.s(6, 3, 1, BLOCK_TORCH, 3);
}

// Church: a cross-shaped cobble tower at the street with the door, windows
// and a ladder to the top, and a low nave behind it with a raised altar.
void tower(const Build& b, const Mats& m, Random&) {
    prepareSite(b, 5, 9, 12, m);
    J j = { b, m };
    j.A(1, 1, 1, 3, 3, 7); j.A(1, 5, 1, 3, 9, 3);
    j.C(1, 0, 0, 3, 0, 8);
    j.C(1, 1, 0, 3, 10, 0);
    j.C(0, 1, 1, 0, 10, 3); j.C(4, 1, 1, 4, 10, 3);
    j.C(0, 0, 4, 0, 4, 7); j.C(4, 0, 4, 4, 4, 7);
    j.C(1, 1, 8, 3, 4, 8);
    j.C(1, 5, 4, 3, 10, 4);
    j.C(1, 5, 5, 3, 5, 7);
    j.C(0, 9, 0, 4, 9, 4);
    j.C(0, 4, 0, 4, 4, 4);
    j.s(0, 11, 2, j.cob()); j.s(4, 11, 2, j.cob()); j.s(2, 11, 0, j.cob()); j.s(2, 11, 4, j.cob());
    // altar
    j.s(1, 1, 6, j.cob()); j.s(1, 1, 7, j.cob()); j.s(2, 1, 7, j.cob()); j.s(3, 1, 6, j.cob()); j.s(3, 1, 7, j.cob());
    j.s(1, 1, 5, j.cst(), 2); j.s(2, 1, 6, j.cst(), 2); j.s(3, 1, 5, j.cst(), 2);
    j.s(1, 2, 7, j.cst(), 1); j.s(3, 2, 7, j.cst(), 0);
    static const int GP[15][3] = {
        {0,2,2}, {0,3,2}, {4,2,2}, {4,3,2}, {0,6,2}, {0,7,2}, {4,6,2}, {4,7,2},
        {2,6,0}, {2,7,0}, {2,6,4}, {2,7,4}, {0,3,5}, {4,3,5}, {2,3,8} };
    for (int i = 0; i < 15; i++) j.s(GP[i][0], GP[i][1], GP[i][2], BLOCK_GLASS_PANE);
    j.s(2, 4, 7, BLOCK_TORCH, 4); j.s(1, 4, 6, BLOCK_TORCH, 1);
    j.s(3, 4, 6, BLOCK_TORCH, 2); j.s(2, 4, 5, BLOCK_TORCH, 3);
    for (int y = 1; y <= 9; y++) j.s(3, y, 3, BLOCK_LADDER, 4);
    j.A(2, 1, 0, 2, 2, 0);
    j.door(2, 1, 0);
}

// Blacksmith: a plank workshop on the west, the open forge under a cobble
// and stone-slab roof, a lava pit behind iron bars, two furnaces, an anvil
// slab and the smith's chest.
void smith(const Build& b, const Mats& m, Random&) {
    prepareSite(b, 10, 7, 7, m);
    J j = { b, m };
    j.A(0, 1, 0, 9, 4, 6);
    j.C(0, 0, 0, 9, 0, 6);
    j.C(0, 4, 0, 9, 4, 6);
    j.f(0, 5, 0, 9, 5, 6, BLOCK_SLAB, j.desert() ? 1 : 0);
    j.A(1, 5, 1, 8, 5, 5);
    j.P(1, 1, 0, 2, 3, 0);
    j.L(0, 1, 0, 0, 4, 0); j.L(3, 1, 0, 3, 4, 0); j.L(0, 1, 6, 0, 4, 6);
    j.s(3, 3, 1, j.pl(), j.pld());
    j.P(3, 1, 2, 3, 3, 2); j.P(4, 1, 3, 5, 3, 3);
    j.P(0, 1, 1, 0, 3, 5); j.P(1, 1, 6, 5, 3, 6);
    j.f(5, 1, 0, 5, 3, 0, BLOCK_FENCE); j.f(9, 1, 0, 9, 3, 0, BLOCK_FENCE);
    j.C(6, 1, 4, 9, 4, 6);
    j.s(7, 1, 5, BLOCK_CALM_LAVA); j.s(8, 1, 5, BLOCK_CALM_LAVA);
    j.s(9, 2, 5, BLOCK_IRON_BARS); j.s(9, 2, 4, BLOCK_IRON_BARS);
    j.A(7, 2, 4, 8, 2, 5);
    j.s(6, 1, 3, j.cob());
    j.s(6, 2, 3, BLOCK_FURNACE, 2); j.s(6, 3, 3, BLOCK_FURNACE, 2);
    j.s(8, 1, 1, BLOCK_DOUBLE_SLAB);
    j.s(0, 2, 2, BLOCK_GLASS_PANE); j.s(0, 2, 4, BLOCK_GLASS_PANE);
    j.s(2, 2, 6, BLOCK_GLASS_PANE); j.s(4, 2, 6, BLOCK_GLASS_PANE);
    j.table(2, 1, 4);
    j.s(1, 1, 5, j.pl(), j.pld());
    j.s(2, 1, 5, j.ost(), 3); j.s(1, 1, 4, j.ost(), 1);
    j.s(5, 1, 5, BLOCK_CHEST, 4);
    villageQueueSpawn(VL_CHEST, 1, b.ox + 5, b.oy, b.oz + 5);
    for (int x = 6; x <= 8; x++) j.s(x, 1, 0, BLOCK_AIR);
    j.s(1, 3, 3, BLOCK_TORCH, 1);
    j.s(7, 3, 1, BLOCK_TORCH, 5);
}

void farm(const Build& b, const Mats& m, Random& r, int fields) {
    // fields x (log, crop, crop, water, crop, crop) + closing log; 9 deep
    const int W = fields * 6 + 1, D = 9;
    prepareSite(b, W, D, 1, m);
    for (int z = 0; z < D; z++)
        for (int x = 0; x < W; x++) b.set(x, -2, z, BLOCK_DIRT);
    static const unsigned char kCrops[3] = { BLOCK_WHEAT, BLOCK_CARROTS, BLOCK_POTATOES };
    for (int f = 0; f < fields; f++) {
        const unsigned char crop = kCrops[r.nextInt(3)];
        for (int z = 0; z < D; z++)
            for (int i = 0; i < 7; i++) {
                const int x = f * 6 + i;
                const bool border = i == 0 || i == 6 || z == 0 || z == D - 1;
                if (border) { b.set(x, -1, z, m.frame == BLOCK_LOG ? BLOCK_LOG : m.found, 0); continue; }
                if (i == 3) { b.set(x, -1, z, BLOCK_CALM_WATER); continue; }
                b.set(x, -1, z, BLOCK_FARMLAND, 7);
                b.set(x, 0, z, crop, (unsigned char)(2 + r.nextInt(6)));
            }
    }
}

void hayPen(const Build& b, const Mats& m, Random& r) {
    const int W = 9, D = 9;
    prepareSite(b, W, D, 1, m);
    for (int z = 0; z < D; z++)
        for (int x = 0; x < W; x++) {
            b.set(x, -1, z, m.found == BLOCK_SANDSTONE ? BLOCK_SAND : BLOCK_GRASS);
            if (x == 0 || z == 0 || x == W - 1 || z == D - 1)
                b.set(x, 0, z, (z == 0 && x == 4) ? BLOCK_FENCE_GATE : BLOCK_FENCE);
        }
    for (int i = 0; i < 6; i++) {
        const int x = 1 + r.nextInt(W - 2), z = 2 + r.nextInt(D - 3);
        int y = 0;
        while (y < 2 && b.get(x, y, z) == BLOCK_HAY_BLOCK) y++;
        b.set(x, y, z, BLOCK_HAY_BLOCK);
    }
}

void well(const Build& b, const Mats& m) {
    const int W = 6, D = 6;
    prepareSite(b, W, D, 4, m);
    for (int z = 0; z < D; z++)
        for (int x = 0; x < W; x++) b.set(x, -1, z, m.path);
    // shaft
    for (int y = -5; y <= -1; y++)
        for (int z = 1; z < D - 1; z++)
            for (int x = 1; x < W - 1; x++) {
                const bool rim = x == 1 || z == 1 || x == W - 2 || z == D - 2;
                b.set(x, y, z, rim ? m.found : BLOCK_CALM_WATER);
            }
    for (int z = 1; z < D - 1; z++)
        for (int x = 1; x < W - 1; x++)
            if (x == 1 || z == 1 || x == W - 2 || z == D - 2) b.set(x, 0, z, m.found);
    // posts and roof
    const int px[4] = { 1, W - 2, 1, W - 2 }, pz[4] = { 1, 1, D - 2, D - 2 };
    for (int i = 0; i < 4; i++) { b.set(px[i], 1, pz[i], BLOCK_FENCE); b.set(px[i], 2, pz[i], BLOCK_FENCE); }
    b.fill(1, 3, 1, W - 2, 3, D - 2, m.found);
    b.set(2, 4, 2, BLOCK_TORCH, 5);
    b.set(W - 3, 4, D - 3, BLOCK_TORCH, 5);
}

void lamp(const Build& b) {
    b.set(0, 0, 0, BLOCK_FENCE);
    b.set(0, 1, 0, BLOCK_FENCE);
    b.set(0, 2, 0, BLOCK_FENCE);
    b.set(0, 3, 0, BLOCK_WOOL, 15);
    b.set(-1, 3, 0, BLOCK_TORCH, 2);
    b.set(1, 3, 0, BLOCK_TORCH, 1);
    b.set(0, 3, -1, BLOCK_TORCH, 4);
    b.set(0, 3, 1, BLOCK_TORCH, 3);
}

// Surface y (first air above ground) at world x,z; ignores trees and plants.
int surfaceAt(World* w, int x, int z) { return heightmapAt(w, x, z); }

void road(World* w, int x, int z, const Mats& m) {
    const int y = surfaceAt(w, x, z);
    if (y <= 1) return;
    const unsigned char top = worldBlock(w, x, y - 1, z);
    const unsigned char above = worldBlock(w, x, y, z);
    if (isWaterId(above)) {
        // bridge over shallow water at the surface
        int wy = y;
        while (wy < WORLD_H - 1 && isWaterId(worldBlock(w, x, wy + 1, z))) wy++;
        if (wy - y < 4) setBlock(w, x, wy, z, BLOCK_PLANKS);
        return;
    }
    if (top == BLOCK_GRASS || top == BLOCK_DIRT || top == BLOCK_SAND || top == BLOCK_GRAVEL ||
        top == BLOCK_STONE || top == BLOCK_CLAY || top == BLOCK_SANDSTONE)
        setBlock(w, x, y - 1, z, m.path, 0);
    for (int dy = 0; dy < 3; dy++) {
        const unsigned char c = worldBlock(w, x, y + dy, z);
        if (c != BLOCK_AIR && clutter(c) && c != BLOCK_LOG && !isLeaf(c)) setBlock(w, x, y + dy, z, BLOCK_AIR);
    }
}

} // namespace

// Test builds: the newer village buildings in a row along +x from (x, y, z):
// hut, small house (pitched), small house (railing), big house, blacksmith, church.
void villageDebugBuild(World* w, int x, int y, int z) {
    Random r(1234);
    int ox = x;
    for (int i = 0; i < 7; i++) {
        const Build b = { w, ox, y, z, ox - 2, z - 2 };
        switch (i) {
        case 0: hut(b, kPlains, r); ox += 7; break;
        case 1: { Random rr(5); smallHouse(b, kPlains, rr); ox += 8; break; }
        case 2: butcher(b, kPlains, r); ox += 12; break;
        case 3: bigHouse(b, kPlains, r); ox += 13; break;
        case 4: library(b, kPlains, r); ox += 12; break;
        case 5: smith(b, kPlains, r); ox += 13; break;
        default: tower(b, kPlains, r); break;
        }
    }
    const Build lb = { w, x - 3, y, z - 3, x - 5, z - 5 };
    lamp(lb);
}

void McpeGen::villageLookup(int cellX, int cellZ, void* out) {
    Village& v = *(Village*)out;
    const int rx = floorDiv(cellX, REGION), rz = floorDiv(cellZ, REGION);
    for (int i = 0; i < 4; i++) {
        const RegionCache& c = s_cache[i];
        if (c.valid && c.seed == worldSeed && c.rx == rx && c.rz == rz) { v = c.v; return; }
    }
    v.exists = false;
    const unsigned int h = vhash(worldSeed, rx, rz, 0x56494C4Cu);
    if ((int)(h % 100u) < VILLAGE_PCT) {
        v.r   = 2 + (int)((h >> 8) & 1u);
        v.vcx = rx * REGION + 4 + (int)((h >> 12) % (unsigned)(REGION - 8));
        v.vcz = rz * REGION + 4 + (int)((h >> 20) % (unsigned)(REGION - 8));
        // biome at the centre; computeBiome overwrites the per-chunk arrays the
        // later decoration phases still read, so save and restore them.
        float t[16 * 16], d[16 * 16];
        memcpy(t, mTemp, sizeof(t)); memcpy(d, mDownfall, sizeof(d));
        computeBiome(v.vcx, v.vcz);
        const BiomeId b = classifyBiome(mTemp[8 * 16 + 8], mDownfall[8 * 16 + 8]);
        // MCPE has no ocean biome, so an open biome can still be sea: sample the
        // terrain density of the centre chunk (5x5 grid, 4 blocks apart, the
        // same call prepareChunk makes) at sea level and want it mostly land.
        // taiga and forests take villages too (clearings); rainforest,
        // swamp and tundra stay empty
        bool land = false;
        if (openBiome(b) || b == B_TAIGA || b == B_FOREST || b == B_SEASONAL) {
            const float* g = getHeights(v.vcx * 4, 0, v.vcz * 4, 5, 17, 5);
            int solid = 0;
            for (int xx = 0; xx < 5; xx++)
                for (int zz = 0; zz < 5; zz++)
                    if (g[(xx * 5 + zz) * 17 + 8] > 0) solid++;   // y = 64
            land = solid >= 16;
        }
        memcpy(mTemp, t, sizeof(t)); memcpy(mDownfall, d, sizeof(d));
        v.exists = land;
        v.desert = b == B_DESERT;
    }
    RegionCache& c = s_cache[s_cacheNext];
    s_cacheNext = (s_cacheNext + 1) & 3;
    c.valid = true; c.seed = worldSeed; c.rx = rx; c.rz = rz; c.v = v;
}

void McpeGen::villageCell(World* w, int chunkX, int chunkZ) {
    Village v;
    villageLookup(chunkX, chunkZ, &v);
    if (!v.exists) return;
    const int di = chunkX - v.vcx, dj = chunkZ - v.vcz, R = v.r;
    const bool insideX = di >= -R && di <= R, insideZ = dj >= -R && dj <= R;
    const bool closeX = di == R + 1, closeZ = dj == R + 1;
    if (!((insideX || closeX) && (insideZ || closeZ))) return;

    const Mats& m = v.desert ? kDesert : kPlains;
    const int ax = chunkX * 16 + 8, az = chunkZ * 16 + 8;   // populate area origin

    // --- streets: west strip (x 0..1) and north strip (z 0..1) ------------
    const bool westStrip  = insideZ || (closeZ && closeX);
    const bool northStrip = insideX || (closeX && closeZ);
    for (int l = 0; l < 16; l++)
        for (int k = 0; k < 2; k++) {
            if (westStrip  && (insideZ || l < 2)) road(w, ax + k, az + l, m);
            if (northStrip && (insideX || l < 2)) road(w, ax + l, az + k, m);
        }
    if (!insideX || !insideZ) return;

    Random r((long)(int)vhash(worldSeed, chunkX, chunkZ, 0x484F5553u));

    // street lamp at the crossing corner of every other cell
    if (((di + dj) & 1) == 0) {
        const int y = surfaceAt(w, ax + 2, az + 2);
        Build lb = { w, ax + 2, y, az + 2, ax, az };
        lamp(lb);
    }

    // --- the plot: local x,z 3..15 (13 x 13) -----------------------------
    enum { T_NONE, T_SMALL, T_BIG, T_LIBRARY, T_TOWER, T_FARM1, T_FARM2, T_HAY, T_WELL, T_HUT, T_SMITH, T_BUTCHER };
    int type;
    if (di == 0 && dj == 0) type = T_WELL;
    else {
        static const unsigned char kPick[16] = {
            T_SMALL, T_SMALL, T_HUT, T_BIG, T_BUTCHER, T_SMITH, T_FARM2, T_FARM2,
            T_FARM1, T_LIBRARY, T_TOWER, T_HAY, T_SMALL, T_HUT, T_BUTCHER, T_FARM1 };
        // desert towns: more small flat-roofed homes and huts, no tower
        static const unsigned char kPickDesert[16] = {
            T_SMALL, T_SMALL, T_HUT, T_HUT, T_BIG, T_BUTCHER, T_SMITH, T_FARM2,
            T_FARM1, T_LIBRARY, T_SMALL, T_HUT, T_FARM1, T_BUTCHER, T_SMALL, T_HAY };
        type = v.desert ? kPickDesert[r.nextInt(16)] : kPick[r.nextInt(16)];
    }
    if (type == T_NONE) return;

    int W, D;
    switch (type) {
    case T_SMALL:   W = 5;  D = 5; break;
    case T_BIG:     W = 9;  D = 11; break;
    case T_BUTCHER: W = 9;  D = 11; break;
    case T_LIBRARY: W = 9;  D = 6; break;
    case T_TOWER:   W = 5;  D = 9; break;
    case T_HUT:     W = 4;  D = 5; break;
    case T_SMITH:   W = 10; D = 7; break;
    case T_FARM1:   W = 7;  D = 9; break;
    case T_FARM2:   W = 13; D = 9; break;
    case T_HAY:     W = 9;  D = 9; break;
    default:        W = 6;  D = 6; break;   // well
    }
    const int lx = 3 + (13 - W) / 2, lz = (type == T_WELL) ? 3 + (13 - D) / 2 : 4;
    const int bx = ax + lx, bz = az + lz;

    // level ground: median surface under the footprint; refuse steep or wet sites
    int hs[13 * 13], n = 0, lo = WORLD_H, hi = 0;
    for (int z = 0; z < D; z++)
        for (int x = 0; x < W; x++) {
            const int y = surfaceAt(w, bx + x, bz + z);
            if (isWaterId(worldBlock(w, bx + x, y, bz + z))) return;
            hs[n++] = y;
            if (y < lo) lo = y;
            if (y > hi) hi = y;
        }
    if (hi - lo > MAX_SLOPE || lo < 60) return;
    for (int i = 1; i < n; i++) {   // insertion sort, n <= 117
        int v2 = hs[i], j = i - 1;
        while (j >= 0 && hs[j] > v2) { hs[j + 1] = hs[j]; j--; }
        hs[j + 1] = v2;
    }
    const int base = hs[n / 2];
    if (base + 16 >= WORLD_H) return;

    Build b = { w, bx, base, bz, ax, az };
    switch (type) {
    case T_SMALL:   smallHouse(b, m, r); break;
    case T_BIG:     bigHouse(b, m, r); break;
    case T_LIBRARY: library(b, m, r); break;
    case T_TOWER:   tower(b, m, r); break;
    case T_HUT:     hut(b, m, r); break;
    case T_BUTCHER: butcher(b, m, r); break;
    case T_SMITH:   smith(b, m, r); break;
    case T_FARM1:   farm(b, m, r, 1); break;
    case T_FARM2:   farm(b, m, r, 2); break;
    case T_HAY:     hayPen(b, m, r); break;
    default:
        well(b, m);
        // the village's guard and a villager loitering by the well
        villageQueueSpawn(VL_GOLEM, 0, bx - 2, surfaceAt(w, bx - 2, bz + 2), bz + 2);
        villageQueueSpawn(VL_VILLAGER, r.nextInt(6), bx + W + 1, surfaceAt(w, bx + W + 1, bz + 2), bz + 2);
        // chickens about the well, and herds grazing round the village
        for (int i = 0; i < 2; i++) {
            const int sx = bx - 1 + i * (W + 2), sz = bz - 2;
            villageQueueSpawn(VL_ANIMAL, EntityTypes::IdChicken, sx, surfaceAt(w, sx, sz), sz);
        }
        static const int kHerd[4] = { EntityTypes::IdCow, EntityTypes::IdSheep, EntityTypes::IdPig, EntityTypes::IdSheep };
        for (int g = 0; g < 3; g++) {
            const float ang = (r.nextInt(360) + g * 120) * 0.0174533f;
            const int dist = 16 + r.nextInt(10);
            const int hx = bx + (int)(cosf(ang) * dist), hz = bz + (int)(sinf(ang) * dist);
            const int kind = kHerd[r.nextInt(4)], n = 2 + r.nextInt(2);
            for (int i = 0; i < n; i++) {
                const int sx = hx + r.nextInt(5) - 2, sz = hz + r.nextInt(5) - 2;
                villageQueueSpawn(VL_ANIMAL, kind, sx, surfaceAt(w, sx, sz), sz);
            }
        }
        return;
    }

    // who lives here: they wait outside, between the plot and the street
    {
        int prof = 0, count = 1;
        switch (type) {
        case T_SMALL:   prof = r.nextInt(2) ? 0 : 4; break;            // farmer or butcher
        case T_BIG:     prof = r.nextInt(2) ? 0 : 3; count = 2; break; // farmer or smith
        case T_LIBRARY: prof = 1; break;
        case T_TOWER:   prof = 2; break;
        case T_HUT:     prof = r.nextInt(2) ? 0 : 5; break;
        case T_BUTCHER: prof = 4; break;
        case T_SMITH:   prof = 3; break;
        case T_HAY:     prof = 4; break;
        default:        prof = 0; break;                               // farms
        }
        for (int i = 0; i < count; i++) {
            const int sx = bx + 1 + i * 2, sz = bz - 2;
            villageQueueSpawn(VL_VILLAGER, prof, sx, surfaceAt(w, sx, sz), sz);
        }
    }
    // the village's animals: a herd in the pen, chickens by the fields,
    // now and then one wandering about a house
    if (type == T_HAY) {
        const int roll = r.nextInt(4);
        const int kind = roll == 0 ? EntityTypes::IdPig : roll == 1 ? EntityTypes::IdHorse
                       : (r.nextInt(2) ? EntityTypes::IdCow : EntityTypes::IdSheep);
        for (int i = 0; i < 3; i++) {
            const int sx = bx + 2 + i * 2, sz = bz + 1;
            villageQueueSpawn(VL_ANIMAL, kind, sx, base, sz);
        }
    } else if (type == T_FARM1 || type == T_FARM2) {
        for (int i = 0; i < 2; i++) {
            const int sx = bx + 2 + i * 3, sz = bz - 2;
            villageQueueSpawn(VL_ANIMAL, EntityTypes::IdChicken, sx, surfaceAt(w, sx, sz), sz);
        }
    } else if (r.nextInt(5) < 2) {
        static const int kPet[6] = { EntityTypes::IdChicken, EntityTypes::IdPig, EntityTypes::IdSheep, EntityTypes::IdCow,
                                     EntityTypes::IdCat, EntityTypes::IdCat };
        const int sx = bx - 2, sz = bz - 2;
        villageQueueSpawn(VL_ANIMAL, kPet[r.nextInt(6)], sx, surfaceAt(w, sx, sz), sz);
    }

    // path from the door (centre of the north wall) to the north street
    if (type != T_FARM1 && type != T_FARM2 && type != T_HAY) {
        const int doorX = (type == T_LIBRARY || type == T_HUT) ? 1 : (type == T_SMITH) ? 7 : 2;
        for (int z = az + 2; z < bz; z++) road(w, bx + doorX, z, m);
        // stairs up to the door when it sits above the path: one stair per
        // block of height, running out toward the street, filled underneath
        for (int k = 0; k < 4; k++) {
            const int sz = bz - 1 - k, top = base - 1 - k;
            const int py = surfaceAt(w, bx + doorX, sz);
            if (py > top) break;
            for (int y = py; y < top; y++) setBlock(w, bx + doorX, y, sz, m.found);
            setBlock(w, bx + doorX, top, sz, m.stairs, 2);
            setBlock(w, bx + doorX, top + 1, sz, BLOCK_AIR);
            setBlock(w, bx + doorX, top + 2, sz, BLOCK_AIR);
        }
    }
}

#ifdef VILLAGE_DEBUG
// Diagnostic build only (`make EXTRA_CFLAGS=-DVILLAGE_DEBUG`): lists the
// villages around the origin, biome check included, in villages_debug.txt.
#include <stdio.h>
#include "platform/path.h"
void McpeGen::villageDebugDump() {
    FILE* f = fopen(savePath("villages_debug.txt"), "w");
    if (!f) return;
    fprintf(f, "seed %ld\n", worldSeed);
    for (int rz = -12; rz <= 12; rz++)
        for (int rx = -12; rx <= 12; rx++) {
            Village v;
            villageLookup(rx * REGION, rz * REGION, &v);
            if (v.exists)
                fprintf(f, "well x=%d z=%d r=%d %s\n", v.vcx * 16 + 16, v.vcz * 16 + 16, v.r,
                        v.desert ? "desert" : "plains");
        }
    fclose(f);
}
#endif
