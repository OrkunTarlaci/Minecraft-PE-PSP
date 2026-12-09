#include "world/level/levelgen/stronghold.h"
#include "world/level/levelgen/features.h"
#include "world/level/levelgen/Random.h"
#include "world/level/world.h"
#include "world/level/chunk/chunk.h"
#include <cmath>
#include <cstdio>

// A stronghold is a fixed set of rooms joined by corridors, all on one floor
// (floor blocks at STRONGHOLD_Y - 1). Positions are relative to the portal
// centre (sx, sz); the layout spans about 57 x 55 blocks:
//
//                      [portal room]
//                            |
//   [library] ---------- [fountain] ---------- [prison]
//                            |
//                      [stair tower]
static int floorY() { return STRONGHOLD_Y - 1; }

void strongholdPos(long seed, int index, int* x, int* z) {
    Random r((long)((unsigned int)seed ^ 0x5354524Fu));
    const float base = r.nextFloat() * 6.2831853f;
    int dist[STRONGHOLD_COUNT];
    for (int i = 0; i < STRONGHOLD_COUNT; i++) dist[i] = 448 + r.nextInt(256);
    const float a = base + index * (6.2831853f / STRONGHOLD_COUNT);
    const int wx = (int)floorf(cosf(a) * dist[index]), wz = (int)floorf(sinf(a) * dist[index]);
    *x = (wx >> 4) * 16 + 8;
    *z = (wz >> 4) * 16 + 8;
}

void strongholdNearest(long seed, float x, float z, int* sx, int* sz) {
    float best = 1e30f;
    for (int i = 0; i < STRONGHOLD_COUNT; i++) {
        int hx, hz; strongholdPos(seed, i, &hx, &hz);
        const float dx = hx - x, dz = hz - z, d = dx * dx + dz * dz;
        if (d < best) { best = d; *sx = hx; *sz = hz; }
    }
}

static unsigned int cellHash(int x, int y, int z) {
    unsigned int h = (unsigned int)x * 73856093u ^ (unsigned int)y * 19349663u ^ (unsigned int)z * 83492791u;
    h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15;
    return h;
}

static void brick(World* w, int x, int y, int z, unsigned int h) {
    const unsigned int v = h % 10;
    setBlock(w, x, y, z, BLOCK_STONE_BRICKS, v < 2 ? SB_MOSSY : v < 4 ? SB_CRACKED : 0);
}

enum { DOOR_N = 1, DOOR_S = 2, DOOR_E = 4, DOOR_W = 8 };

// Outer walls of a room with 3 x 3 doorways in the middle of the given sides.
// Returns true when the cell was part of the shell (and has been written).
static bool shell(World* w, int lx, int ly, int lz, int W, int H, int D, int doors,
                  int x, int y, int z, unsigned int h) {
    const bool wall = lx == 0 || lx == W - 1 || ly == 0 || ly == H - 1 || lz == 0 || lz == D - 1;
    if (!wall) return false;
    if (ly >= 1 && ly <= 3) {
        const int cx = (W - 1) / 2, cz = (D - 1) / 2;
        const bool inX = lx >= cx - 1 && lx <= cx + 1, inZ = lz >= cz - 1 && lz <= cz + 1;
        if (((doors & DOOR_N) && lz == D - 1 && inX) || ((doors & DOOR_S) && lz == 0 && inX) ||
            ((doors & DOOR_E) && lx == W - 1 && inZ) || ((doors & DOOR_W) && lx == 0 && inZ)) {
            setBlock(w, x, y, z, BLOCK_AIR);
            return true;
        }
    }
    brick(w, x, y, z, h);
    return true;
}

// --- portal room (Java layout): 11 x 8 x 16 ----------------------------------
static void portalRoom(World* w, int lx, int ly, int lz, int x, int y, int z, unsigned int h) {
    if (lx == 0 || lx == 10 || ly == 0 || ly == 7 || lz == 0 || lz == 15) {
        const bool sideBars = (lx == 0 || lx == 10) && ly >= 3 && ly <= 4 && lz >= 3 && lz <= 13 && (lz & 1);
        const bool backBars = lz == 15 && ly >= 3 && ly <= 4 && lx >= 2 && lx <= 8 && !(lx & 1);
        if (sideBars || backBars) { setBlock(w, x, y, z, BLOCK_IRON_BARS); return; }
        shell(w, lx, ly, lz, 11, 8, 16, DOOR_S, x, y, z, h);
        return;
    }
    // ledge running round the room just under the ceiling
    if (ly == 6 && (lx == 1 || lx == 9 || lz <= 2 || lz == 14)) { brick(w, x, y, z, h); return; }
    // two lava pools beside the door, in stone basins
    if (ly == 1 && lz >= 1 && lz <= 4 && (lx <= 2 || lx >= 8)) {
        if ((lx == 1 || lx == 9) && lz <= 3) setBlock(w, x, y, z, BLOCK_CALM_LAVA);
        else brick(w, x, y, z, h);
        return;
    }
    // staircase up to the portal with the spawner on its top step
    if (lx >= 4 && lx <= 6) {
        const int step = lz - 4;                 // 0 1 2 at heights 1 2 3
        if (step >= 0 && step <= 2 && ly == step + 1) {
            if (lx == 5 && step == 2) setBlock(w, x, y, z, BLOCK_MOB_SPAWNER);
            else setBlock(w, x, y, z, BLOCK_STAIRS_STONE_BRICK, 2);
            return;
        }
        if (lz >= 5 && lz <= 7 && ly >= 1 && ly <= lz - 4) { brick(w, x, y, z, h); return; }
    }
    // raised platform: lava under the portal, frames ringed on top
    if (lx >= 3 && lx <= 7 && lz >= 8 && lz <= 12) {
        const bool inner = lx >= 4 && lx <= 6 && lz >= 9 && lz <= 11;
        const bool corner = (lx == 3 || lx == 7) && (lz == 8 || lz == 12);
        if (ly == 1) { if (inner) setBlock(w, x, y, z, BLOCK_CALM_LAVA); else brick(w, x, y, z, h); return; }
        if (ly == 2) { if (inner) setBlock(w, x, y, z, BLOCK_AIR); else brick(w, x, y, z, h); return; }
        if (ly == 3 && !inner && !corner) {
            setBlock(w, x, y, z, BLOCK_END_PORTAL_FRAME, (h % 10 == 0) ? 4 : 0);   // ~1 in 10 has an eye
            return;
        }
    }
    setBlock(w, x, y, z, BLOCK_AIR);
}

// --- corridors: 5 wide, 5 high, torches on alternate walls --------------------
static void corridor(World* w, int lx, int ly, int lz, bool alongZ,
                     int x, int y, int z, unsigned int h) {
    const int a = alongZ ? lx : lz;          // across the corridor 0..4
    const int t = alongZ ? lz : lx;          // along it
    if (a == 0 || a == 4 || ly == 0 || ly == 4) { brick(w, x, y, z, h); return; }
    if (ly == 2 && t % 6 == 3) {
        const bool left = ((t / 6) & 1) == 0;
        if (left && a == 1)  { setBlock(w, x, y, z, BLOCK_TORCH, alongZ ? 1 : 3); return; }
        if (!left && a == 3) { setBlock(w, x, y, z, BLOCK_TORCH, alongZ ? 2 : 4); return; }
    }
    if (ly == 3 && (a == 1 || a == 3) && h % 37 == 0) { setBlock(w, x, y, z, BLOCK_COBWEB); return; }
    setBlock(w, x, y, z, BLOCK_AIR);
}

// --- fountain crossing: 11 x 7 x 11 ------------------------------------------
static void fountainRoom(World* w, int lx, int ly, int lz, int x, int y, int z, unsigned int h) {
    if (shell(w, lx, ly, lz, 11, 7, 11, DOOR_N | DOOR_S | DOOR_E | DOOR_W, x, y, z, h)) return;
    const int dx = lx - 5, dz = lz - 5;
    const int adx = dx < 0 ? -dx : dx, adz = dz < 0 ? -dz : dz;
    if (dx == 0 && dz == 0) {                                  // the pillar, a lamp near the top
        setBlock(w, x, y, z, ly == 4 ? BLOCK_GLOWSTONE : BLOCK_STONE_BRICKS, 0);
        return;
    }
    if (ly == 1 && adx <= 1 && adz <= 1) { setBlock(w, x, y, z, BLOCK_CALM_WATER); return; }
    if (ly == 1 && adx <= 2 && adz <= 2) { brick(w, x, y, z, h); return; }   // basin rim
    if (ly == 3 && adx + adz == 1) {                           // torches round the pillar
        const unsigned char d = dx == -1 ? 2 : dx == 1 ? 1 : dz == -1 ? 4 : 3;
        setBlock(w, x, y, z, BLOCK_TORCH, d);
        return;
    }
    if ((lx == 1 || lx == 9) && (lz == 1 || lz == 9)) { brick(w, x, y, z, h); return; }   // corner pillars
    setBlock(w, x, y, z, BLOCK_AIR);
}

// --- library: 15 x 11 x 15, balcony, chandelier, cobwebs ----------------------
static void library(World* w, int lx, int ly, int lz, int x, int y, int z, unsigned int h) {
    if (shell(w, lx, ly, lz, 15, 11, 15, DOOR_E, x, y, z, h)) return;
    const bool wallRing = lx == 1 || lx == 13 || lz == 1 || lz == 13;
    const bool balcony = lx <= 4 || lx >= 10 || lz <= 4 || lz >= 10;
    if (lx >= 11 && lz >= 6 && lz <= 8 && ly <= 3) { setBlock(w, x, y, z, BLOCK_AIR); return; }   // entrance
    // ladder up to the balcony against the back shelves
    if (lx == 7 && lz == 12 && ly <= 6) { setBlock(w, x, y, z, BLOCK_LADDER, 2); return; }
    if (ly == 6 && (balcony || wallRing)) { setBlock(w, x, y, z, BLOCK_PLANKS); return; }
    if (wallRing) {
        const int along = (lx == 1 || lx == 13) ? lz : lx;
        setBlock(w, x, y, z, (along % 4 == 1) ? BLOCK_PLANKS : BLOCK_BOOKSHELF);
        return;
    }
    // torches on the plank pillars
    if (ly == 3 || ly == 8) {
        if (lx == 2  && lz % 4 == 1) { setBlock(w, x, y, z, BLOCK_TORCH, 1); return; }
        if (lx == 12 && lz % 4 == 1) { setBlock(w, x, y, z, BLOCK_TORCH, 2); return; }
        if (lz == 2  && lx % 4 == 1) { setBlock(w, x, y, z, BLOCK_TORCH, 3); return; }
        if (lz == 12 && lx % 4 == 1) { setBlock(w, x, y, z, BLOCK_TORCH, 4); return; }
    }
    // free-standing shelves on the ground floor
    if (ly <= 3) {
        const bool rowZ = (lz == 3 || lz == 11) && lx >= 3 && lx <= 11 && (lx < 6 || lx > 8);
        const bool rowX = (lx == 3 || lx == 11) && lz >= 4 && lz <= 10 && (lz < 6 || lz > 8);
        if (rowZ || rowX) { setBlock(w, x, y, z, BLOCK_BOOKSHELF); return; }
    }
    // railing round the balcony opening, torches on its corners
    const bool edge = ((lx == 4 || lx == 10) && lz >= 4 && lz <= 10) || ((lz == 4 || lz == 10) && lx >= 4 && lx <= 10);
    const bool corner = (lx == 4 || lx == 10) && (lz == 4 || lz == 10);
    if (ly == 7 && edge) { setBlock(w, x, y, z, BLOCK_FENCE); return; }
    if (ly == 8 && corner) { setBlock(w, x, y, z, BLOCK_TORCH, 5); return; }
    // chandelier hanging from the ceiling
    const int cd = (lx - 7) * (lx - 7) + (lz - 7) * (lz - 7);
    if (cd == 0 && ly >= 7) { setBlock(w, x, y, z, BLOCK_FENCE); return; }
    if (cd == 1 && ly == 7) { setBlock(w, x, y, z, BLOCK_FENCE); return; }
    if (cd == 1 && ly == 8) { setBlock(w, x, y, z, BLOCK_TORCH, 5); return; }
    // more shelves behind the balcony walkway
    if (ly >= 7 && ly <= 9 && (lx == 2 || lx == 12 || lz == 2 || lz == 12) && !(lx == 7 && lz == 12) && h % 3 == 0) {
        setBlock(w, x, y, z, BLOCK_BOOKSHELF); return;
    }
    // cobwebs, thickest in the corners
    const bool nook = (lx <= 3 || lx >= 11) && (lz <= 3 || lz >= 11);
    if (!(lx == 7 && lz >= 11) && ((ly <= 5 && h % (nook ? 5 : 19) == 0) || (ly >= 7 && h % 23 == 0))) {
        setBlock(w, x, y, z, BLOCK_COBWEB); return;
    }
    setBlock(w, x, y, z, BLOCK_AIR);
}

// --- prison: 9 x 5 x 11, four cells behind iron bars --------------------------
static void prison(World* w, int lx, int ly, int lz, int x, int y, int z, unsigned int h) {
    if (shell(w, lx, ly, lz, 9, 5, 11, DOOR_W, x, y, z, h)) return;
    if (lz == 3 || lz == 7) {                                   // cell fronts
        if (lx == 4) { brick(w, x, y, z, h); return; }
        if ((lx == 2 || lx == 6) && ly <= 2) { setBlock(w, x, y, z, BLOCK_AIR); return; }   // cell doors
        setBlock(w, x, y, z, BLOCK_IRON_BARS);
        return;
    }
    if (lx == 4 && (lz <= 2 || lz >= 8)) { brick(w, x, y, z, h); return; }   // walls between cells
    if (ly == 2 && lx == 7 && lz == 5) { setBlock(w, x, y, z, BLOCK_TORCH, 2); return; }
    if ((lz <= 2 || lz >= 8) && ly == 3 && h % 4 == 0) { setBlock(w, x, y, z, BLOCK_COBWEB); return; }
    setBlock(w, x, y, z, BLOCK_AIR);
}

// --- stair tower: 7 x 18 x 7, a spiral round a central pillar -----------------
static void stairTower(World* w, int lx, int ly, int lz, int x, int y, int z, unsigned int h) {
    if (shell(w, lx, ly, lz, 7, 18, 7, DOOR_N, x, y, z, h)) return;
    if (lx >= 2 && lx <= 4 && lz >= 2 && lz <= 4) {             // pillar with a few lamps
        const bool lamp = (ly == 4 && lx == 3 && lz == 4) || (ly == 8 && lx == 4 && lz == 3) ||
                          (ly == 12 && lx == 3 && lz == 2) || (ly == 15 && lx == 2 && lz == 3);
        setBlock(w, x, y, z, lamp ? BLOCK_GLOWSTONE : BLOCK_STONE_BRICKS, 0);
        return;
    }
    // ring cells in climbing order, starting at the door; [2] = climb direction
    static const signed char kRing[15][3] = {
        {3,5,0}, {4,5,0}, {5,5,0}, {5,4,3}, {5,3,3}, {5,2,3}, {5,1,3},
        {4,1,1}, {3,1,1}, {2,1,1}, {1,1,1}, {1,2,2}, {1,3,2}, {1,4,2}, {1,5,2} };
    for (int k = 1; k < 15; k++) {
        if (kRing[k][0] != lx || kRing[k][1] != lz) continue;
        if (ly < k)       brick(w, x, y, z, h);
        else if (ly == k) setBlock(w, x, y, z, BLOCK_STAIRS_STONE_BRICK, kRing[k][2]);
        else              setBlock(w, x, y, z, BLOCK_AIR);
        return;
    }
    setBlock(w, x, y, z, BLOCK_AIR);
}

enum { C_PORTAL, C_CORR_Z, C_CORR_X, C_FOUNTAIN, C_LIBRARY, C_PRISON, C_STAIRS };
struct Piece { signed char type; short x, z, w, h, d; };
// x, z relative to the portal centre; corridors first so rooms cut their doors
static const Piece kPieces[] = {
    { C_CORR_Z,   -2, -20,  5,  5, 10 },
    { C_CORR_X,  -17, -28, 12,  5,  5 },
    { C_CORR_X,    6, -28, 10,  5,  5 },
    { C_CORR_Z,   -2, -42,  5,  5, 11 },
    { C_PORTAL,   -5, -10, 11,  8, 16 },
    { C_FOUNTAIN, -5, -31, 11,  7, 11 },
    { C_LIBRARY, -32, -33, 15, 11, 15 },
    { C_PRISON,   16, -31,  9,  5, 11 },
    { C_STAIRS,   -3, -49,  7, 18,  7 },
};
enum { N_PIECES = (int)(sizeof(kPieces) / sizeof(kPieces[0])) };

static void pieceBlock(World* w, const Piece& p, int lx, int ly, int lz, int x, int y, int z) {
    const unsigned int h = cellHash(x, y, z);
    switch (p.type) {
    case C_PORTAL:   portalRoom(w, lx, ly, lz, x, y, z, h); break;
    case C_CORR_Z:   corridor(w, lx, ly, lz, true, x, y, z, h); break;
    case C_CORR_X:   corridor(w, lx, ly, lz, false, x, y, z, h); break;
    case C_FOUNTAIN: fountainRoom(w, lx, ly, lz, x, y, z, h); break;
    case C_LIBRARY:  library(w, lx, ly, lz, x, y, z, h); break;
    case C_PRISON:   prison(w, lx, ly, lz, x, y, z, h); break;
    case C_STAIRS:   stairTower(w, lx, ly, lz, x, y, z, h); break;
    }
}

// Lights placed while decorating a neighbour that is already lit are not seen
// by the chunk lighter, so the written boxes are relit a little later.
namespace {
struct Relight { int x0, y0, z0, x1, y1, z1, due; };
const int RQ = 32;
Relight s_rq[RQ];
int s_rqN = 0, s_tick = 0;
}

static void queueRelight(int x0, int y0, int z0, int x1, int y1, int z1) {
    for (int i = 0; i < s_rqN; i++) {             // merge with a pending overlapping box
        Relight& r = s_rq[i];
        if (x0 <= r.x1 + 1 && x1 >= r.x0 - 1 && z0 <= r.z1 + 1 && z1 >= r.z0 - 1) {
            if (x0 < r.x0) r.x0 = x0;
            if (z0 < r.z0) r.z0 = z0;
            if (y0 < r.y0) r.y0 = y0;
            if (x1 > r.x1) r.x1 = x1;
            if (z1 > r.z1) r.z1 = z1;
            if (y1 > r.y1) r.y1 = y1;
            r.due = s_tick + 40;
            return;
        }
    }
    if (s_rqN >= RQ) return;
    Relight r = { x0, y0, z0, x1, y1, z1, s_tick + 40 };
    s_rq[s_rqN++] = r;
}

void strongholdLightTick(World* w) {
    ++s_tick;
    for (int i = 0; i < s_rqN; i++) {
        if (s_tick < s_rq[i].due) continue;
        const Relight r = s_rq[i];
        s_rq[i] = s_rq[--s_rqN];
        worldRelightBox(w, r.x0, r.y0, r.z0, r.x1, r.y1, r.z1);
        return;                                     // one box per tick
    }
}

void strongholdClearQueue() { s_rqN = 0; }

static bool frameWithEye(World* w, int x, int y, int z) {
    return worldBlock(w, x, y, z) == BLOCK_END_PORTAL_FRAME && (worldData(w, x, y, z) & 4);
}

bool endPortalTryActivate(World* w, int x, int y, int z) {
    // the frame can sit anywhere on the ring: try every centre that would
    // put it there
    for (int cz = z - 2; cz <= z + 2; cz++)
        for (int cx = x - 2; cx <= x + 2; cx++) {
            bool ok = true;
            for (int dz = -2; dz <= 2 && ok; dz++)
                for (int dx = -2; dx <= 2 && ok; dx++) {
                    const int adx = dx < 0 ? -dx : dx, adz = dz < 0 ? -dz : dz;
                    if (adx == 2 && adz == 2) continue;
                    if (adx <= 1 && adz <= 1) {
                        const unsigned char id = worldBlock(w, cx + dx, y, cz + dz);
                        if (id == BLOCK_END_PORTAL_FRAME) ok = false;
                    } else if (!frameWithEye(w, cx + dx, y, cz + dz)) ok = false;
                }
            if (!ok) continue;
            for (int dz = -1; dz <= 1; dz++)
                for (int dx = -1; dx <= 1; dx++)
                    worldSetBlockAndData(w, cx + dx, y, cz + dz, BLOCK_END_PORTAL, 0);
            worldRebuildAroundNow(w, cx, y, cz);
            return true;
        }
    return false;
}

void strongholdCell(World* w, long seed, int chunkX, int chunkZ) {
    const int ax = chunkX * 16 + 8, az = chunkZ * 16 + 8;   // populate area
    for (int i = 0; i < STRONGHOLD_COUNT; i++) {
        int sx, sz; strongholdPos(seed, i, &sx, &sz);
        if (sx - 40 > ax + 15 || sx + 40 < ax || sz - 56 > az + 15 || sz + 12 < az) continue;
        int bx0 = 1 << 30, bz0 = 1 << 30, bx1 = -(1 << 30), bz1 = -(1 << 30), by1 = 0;
        for (int n = 0; n < N_PIECES; n++) {
            const Piece& p = kPieces[n];
            const int px = sx + p.x, pz = sz + p.z;
            const int x0 = px > ax ? px : ax, x1 = px + p.w - 1 < ax + 15 ? px + p.w - 1 : ax + 15;
            const int z0 = pz > az ? pz : az, z1 = pz + p.d - 1 < az + 15 ? pz + p.d - 1 : az + 15;
            if (x0 > x1 || z0 > z1) continue;
            for (int ly = 0; ly < p.h; ly++)
                for (int z = z0; z <= z1; z++)
                    for (int x = x0; x <= x1; x++)
                        pieceBlock(w, p, x - px, ly, z - pz, x, floorY() + ly, z);
            if (x0 < bx0) bx0 = x0;
            if (x1 > bx1) bx1 = x1;
            if (z0 < bz0) bz0 = z0;
            if (z1 > bz1) bz1 = z1;
            if (p.h > by1) by1 = p.h;
        }
        if (bx0 <= bx1) queueRelight(bx0 - 1, floorY(), bz0 - 1, bx1 + 1, floorY() + by1, bz1 + 1);
    }
}
