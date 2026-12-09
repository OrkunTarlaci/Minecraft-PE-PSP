#include "world/entity/boss/ender_dragon.h"
#include "client/achievement/achievements.h"
#include "world/level/dimension.h"
#include "world/level/world.h"
#include "world/level/level.h"
#include "world/level/chunk/chunk.h"
#include "world/entity/local_player.h"
#include "world/inventory/inventory.h"
#include "client/player/player_state.h"
#include "client/gui/hud.h"
#include "client/gui/screens/menu.h"

#include <pspiofilemgr.h>
#include <cmath>
#include <cstdio>
#include <cstdlib>

extern World g_world;

int g_dimension = DIM_OVERWORLD;
DimensionSwitch g_dimSwitch = { false, 0, 0, 0, 0, false, false };

// Frames after a trip during which the arrival portal does not send the player
// straight back: they have to step out of it first.
static bool s_mustLeavePortal = false;
static int  s_portalTime = 0;
// Home trip from the End: the spawn column may not be loaded yet on arrival,
// so the player is held there and put on the ground once it is.
static bool s_homePending = false;
static int  s_homeX = 0, s_homeY = 0, s_homeZ = 0;
static void placePlayer(float x, int feetY, float z);
static bool resident(int x, int z);

static void placeHome() {
    int top = WORLD_H - 2;
    while (top > 1 && !isSolidBlocking(worldBlock(&g_world, s_homeX, top - 1, s_homeZ))) top--;
    placePlayer(s_homeX + 0.5f, top > 1 ? top : s_homeY, s_homeZ + 0.5f);
}

void dimensionDir(const char* saveDir, int dim, char* out, size_t n) {
    if (dim == DIM_NETHER)   snprintf(out, n, "%s/DIM-1", saveDir);
    else if (dim == DIM_END) snprintf(out, n, "%s/DIM1", saveDir);
    else                     snprintf(out, n, "%s", saveDir);
    if (dim != DIM_OVERWORLD) sceIoMkdir(out, 0777);
}

float dimensionAmbient() {
    if (g_dimension == DIM_NETHER) return 0.10f;
    return 0.05f;
}

extern bool g_saveRequested;

void dimensionRequest(int target, float x, float y, float z, bool viaPortal) {
    if (g_dimSwitch.pending) return;
    g_dimSwitch.pending   = true;
    g_dimSwitch.target    = target;
    g_dimSwitch.x = x; g_dimSwitch.y = y; g_dimSwitch.z = z;
    g_dimSwitch.viaPortal = viaPortal;
    g_dimSwitch.endExit   = (g_dimension == DIM_END && target == DIM_OVERWORLD);
    g_saveRequested = true;   // render.cpp saves, then reloads in the target dimension
}

// --- portal frames ----------------------------------------------------------

static inline bool portalInside(unsigned char b) {
    return b == BLOCK_AIR || b == BLOCK_FIRE || b == BLOCK_PORTAL;
}

// Looks for an obsidian frame around (x, y, z) along the given axis (0 = the
// frame runs along x, 1 = along z) and fills it with portal blocks.
static bool portalTryAxis(World* w, int x, int y, int z, int axis) {
    const int dx = axis == 0 ? 1 : 0, dz = axis == 0 ? 0 : 1;
    if (!portalInside(worldBlock(w, x, y, z))) return false;

    int by = y;   // lowest inside row
    for (int i = 0; i < 21 && portalInside(worldBlock(w, x, by - 1, z)); i++) by--;
    if (worldBlock(w, x, by - 1, z) != BLOCK_OBSIDIAN) return false;

    int lx = x, lz = z;   // first inside column
    for (int i = 0; i < 21 && portalInside(worldBlock(w, lx - dx, by, lz - dz)); i++) { lx -= dx; lz -= dz; }
    if (worldBlock(w, lx - dx, by, lz - dz) != BLOCK_OBSIDIAN) return false;

    int width = 0;
    while (width < 22 && portalInside(worldBlock(w, lx + dx * width, by, lz + dz * width))) width++;
    if (width < 2 || width > 21) return false;
    if (worldBlock(w, lx + dx * width, by, lz + dz * width) != BLOCK_OBSIDIAN) return false;

    int height = 0;
    while (height < 22 && portalInside(worldBlock(w, lx, by + height, lz))) height++;
    if (height < 3 || height > 21) return false;

    for (int i = 0; i < width; i++) {
        const int cx = lx + dx * i, cz = lz + dz * i;
        if (worldBlock(w, cx, by - 1, cz) != BLOCK_OBSIDIAN) return false;
        if (worldBlock(w, cx, by + height, cz) != BLOCK_OBSIDIAN) return false;
        for (int j = 0; j < height; j++)
            if (!portalInside(worldBlock(w, cx, by + j, cz))) return false;
    }
    for (int j = 0; j < height; j++) {
        if (worldBlock(w, lx - dx, by + j, lz - dz) != BLOCK_OBSIDIAN) return false;
        if (worldBlock(w, lx + dx * width, by + j, lz + dz * width) != BLOCK_OBSIDIAN) return false;
    }

    for (int i = 0; i < width; i++)
        for (int j = 0; j < height; j++)
            worldSetBlockAndData(w, lx + dx * i, by + j, lz + dz * i, BLOCK_PORTAL, (unsigned char)axis);
    return true;
}

bool portalTryLight(World* w, int x, int y, int z) {
    if (g_dimension == DIM_END) return false;
    return portalTryAxis(w, x, y, z, 0) || portalTryAxis(w, x, y, z, 1);
}

// Portal blocks whose frame lost a block collapse (called when a block next to
// a portal changes).
void portalCheckBroken(World* w, int x, int y, int z) {
    for (int f = 0; f < 6; f++) {
        const int nx = x + kFaceNeighbor[f][0], ny = y + kFaceNeighbor[f][1], nz = z + kFaceNeighbor[f][2];
        if (worldBlock(w, nx, ny, nz) != BLOCK_PORTAL) continue;
        const int axis = worldData(w, nx, ny, nz) & 1;
        const int dx = axis == 0 ? 1 : 0, dz = axis == 0 ? 0 : 1;
        // A portal block needs portal or obsidian above, below and on both sides
        // along its axis.
        const unsigned char around[4] = {
            worldBlock(w, nx, ny + 1, nz), worldBlock(w, nx, ny - 1, nz),
            worldBlock(w, nx + dx, ny, nz + dz), worldBlock(w, nx - dx, ny, nz - dz) };
        bool ok = true;
        for (int i = 0; i < 4; i++)
            if (around[i] != BLOCK_PORTAL && around[i] != BLOCK_OBSIDIAN) ok = false;
        if (!ok) {
            worldSetBlockAndData(w, nx, ny, nz, BLOCK_AIR, 0);
            portalCheckBroken(w, nx, ny, nz);
        }
    }
}

// --- travel -----------------------------------------------------------------

void dimensionPortalTick() {
    if (!g_dimSwitch.pending) endBossTick();
    LocalPlayer* p = g_level.player;
    if (s_homePending && p && !g_dimSwitch.pending) {
        if (resident(s_homeX, s_homeZ)) { s_homePending = false; placeHome(); }
        else placePlayer(s_homeX + 0.5f, s_homeY, s_homeZ + 0.5f);
        return;
    }
    if (!p || g_dimSwitch.pending || p->health <= 0) return;
    const int bx = (int)floorf(p->x), bz = (int)floorf(p->z);
    const int fy = (int)floorf(p->bb.y0 + 0.01f);
    const unsigned char b0 = worldBlock(&g_world, bx, fy, bz);
    const unsigned char b1 = worldBlock(&g_world, bx, fy + 1, bz);
    const bool nether = b0 == BLOCK_PORTAL || b1 == BLOCK_PORTAL;
    const bool end    = b0 == BLOCK_END_PORTAL || b1 == BLOCK_END_PORTAL;
    if (!nether && !end) { s_portalTime = 0; s_mustLeavePortal = false; return; }
    if (s_mustLeavePortal) return;

    if (end) {
        s_mustLeavePortal = true;
        if (g_dimension == DIM_END) dimensionRequest(DIM_OVERWORLD, 0, 0, 0, false);
        else                        dimensionRequest(DIM_END, 100.5f, 49.0f, 0.5f, false);
        return;
    }
    if (g_dimension == DIM_END) return;

    const bool creative = p->inventory->isCreative();
    if (++s_portalTime < (creative ? 2 : 80)) return;
    s_portalTime = 0;
    s_mustLeavePortal = true;
    const int target = (g_dimension == DIM_NETHER) ? DIM_OVERWORLD : DIM_NETHER;
    const float k = (target == DIM_NETHER) ? 0.125f : 8.0f;
    dimensionRequest(target, floorf(p->x * k) + 0.5f, (float)fy, floorf(p->z * k) + 0.5f, true);
}

static bool resident(int x, int z) { return worldReady(&g_world, x, z); }

static bool standable(int x, int y, int z) {
    if (y < 2 || y + 3 >= WORLD_H) return false;
    const unsigned char below = worldBlock(&g_world, x, y - 1, z);
    if (!isSolidBlocking(below) || isLavaId(below)) return false;
    for (int i = 0; i < 3; i++) {
        const unsigned char b = worldBlock(&g_world, x, y + i, z);
        if (b != BLOCK_AIR) return false;
    }
    return true;
}

static void put(int x, int y, int z, unsigned char id, unsigned char data = 0) {
    worldSetBlockAndData(&g_world, x, y, z, id, data);
}

// Builds a 4 x 5 obsidian portal along x with its lowest inside row at y, plus
// a small obsidian floor in front and behind, and clears the air around it.
static void buildPortal(int x, int y, int z) {
    for (int i = -1; i <= 4; i++)
        for (int k = -1; k <= 1; k++) {
            put(x + i, y - 1, z + k, BLOCK_OBSIDIAN);
            for (int j = 0; j < 4; j++) put(x + i, y + j, z + k, BLOCK_AIR);
        }
    for (int i = 0; i < 4; i++) { put(x + i, y - 1, z, BLOCK_OBSIDIAN); put(x + i, y + 3, z, BLOCK_OBSIDIAN); }
    for (int j = 0; j < 3; j++) { put(x, y + j, z, BLOCK_OBSIDIAN); put(x + 3, y + j, z, BLOCK_OBSIDIAN); }
    for (int i = 1; i <= 2; i++)
        for (int j = 0; j < 3; j++) put(x + i, y + j, z, BLOCK_PORTAL, 0);
}

static void placePlayer(float x, int feetY, float z) {
    LocalPlayer* p = g_level.player;
    p->setPos(x, feetY + PLAYER_EYE, z);   // moves the bounding box too
    p->xo = p->xOld = p->x; p->yo = p->yOld = p->y; p->zo = p->zOld = p->z;
    p->xd = p->yd = p->zd = 0.0f;
    p->fallDistance = 0.0f;
}

void dimensionArrive() {
    if (!g_dimSwitch.pending) return;
    g_dimSwitch.pending = false;
    LocalPlayer* p = g_level.player;
    if (!p) return;
    if (g_dimension == DIM_NETHER) achUnlock(ACH_PORTAL);
    if (g_dimension == DIM_END) achUnlock(ACH_THE_END);
    s_mustLeavePortal = true;
    s_portalTime = 0;

    if (g_dimSwitch.endExit) {
        int sx = g_level.spawnX, sy = g_level.spawnY, sz = g_level.spawnZ;
        if (p->hasRespawnPosition()) { sx = p->respawnX; sy = p->respawnY; sz = p->respawnZ; }
        s_homeX = sx; s_homeY = sy; s_homeZ = sz;
        s_homePending = !resident(sx, sz);
        if (s_homePending) placePlayer(sx + 0.5f, sy, sz + 0.5f);
        else placeHome();
        // First trip home after the dragon fight: roll the end credits.
        if ((g_endFlags & END_FLAG_DRAGON_KILLED) && !(g_endFlags & END_FLAG_CREDITS_SEEN)) {
            g_endFlags |= END_FLAG_CREDITS_SEEN;
            creditsOpen();
        }
        return;
    }

    if (g_dimension == DIM_END) {
        // Obsidian landing platform, as in Java Edition.
        const int x = 100, y = 48, z = 0;
        for (int i = -2; i <= 2; i++)
            for (int k = -2; k <= 2; k++) {
                put(x + i, y, z + k, BLOCK_OBSIDIAN);
                for (int j = 1; j <= 3; j++) put(x + i, y + j, z + k, BLOCK_AIR);
            }
        placePlayer(x + 0.5f, y + 1, z + 0.5f);
        return;
    }

    const int tx = (int)floorf(g_dimSwitch.x), tz = (int)floorf(g_dimSwitch.z);
    int ty = (int)g_dimSwitch.y;
    if (g_dimension == DIM_NETHER) { if (ty < 8) ty = 8; if (ty > 118) ty = 118; }

    // 1. an existing portal close by (128 blocks in the Overworld, 16 in the
    // Nether, as in Java Edition: one Nether block is eight Overworld blocks)
    const int R = (g_dimension == DIM_OVERWORLD) ? 128 : 16;
    int best = -1, bx = 0, by = 0, bz = 0;
    for (int dz = -R; dz <= R; dz++)
        for (int dx = -R; dx <= R; dx++) {
            const int x = tx + dx, z = tz + dz;
            if (!resident(x, z)) continue;
            for (int y = 1; y < WORLD_H - 1; y++) {
                if (worldBlock(&g_world, x, y, z) != BLOCK_PORTAL) continue;
                if (worldBlock(&g_world, x, y - 1, z) == BLOCK_PORTAL) continue;
                const int d = dx * dx + dz * dz + (y - ty) * (y - ty);
                if (best < 0 || d < best) { best = d; bx = x; by = y; bz = z; }
            }
        }
    if (best >= 0) {
        // step out of the portal, so a reload does not send the player back
        static const int kSide[4][2] = { {0, 1}, {0, -1}, {1, 0}, {-1, 0} };
        for (int i = 0; i < 4; i++) {
            const int sx = bx + kSide[i][0], sz = bz + kSide[i][1];
            if (worldBlock(&g_world, sx, by, sz) == BLOCK_AIR && worldBlock(&g_world, sx, by + 1, sz) == BLOCK_AIR) {
                placePlayer(sx + 0.5f, by, sz + 0.5f);
                return;
            }
        }
        placePlayer(bx + 0.5f, by, bz + 0.5f);
        return;
    }

    // 2. build one on the nearest standable spot
    best = -1;
    for (int r = 0; r <= 12 && best < 0; r++)
        for (int dz = -r; dz <= r; dz++)
            for (int dx = -r; dx <= r; dx++) {
                if (abs(dx) != r && abs(dz) != r) continue;
                const int x = tx + dx, z = tz + dz;
                if (!resident(x, z) || !resident(x + 3, z + 1) || !resident(x - 1, z - 1)) continue;
                for (int dy = 0; dy < 48; dy++)
                    for (int s = -1; s <= 1; s += 2) {
                        const int y = ty + dy * s;
                        if (!standable(x, y, z) || !standable(x + 3, y, z)) continue;
                        const int d = dx * dx + dz * dz + dy * dy;
                        if (best < 0 || d < best) { best = d; bx = x; by = y; bz = z; }
                    }
            }
    if (best < 0) {
        // Nowhere to stand: carve the portal room out of the rock.
        bx = tx; bz = tz; by = (g_dimension == DIM_NETHER) ? 64 : ty;
        if (by < 4) by = 70;
    }
    buildPortal(bx - 1, by, bz);
    placePlayer(bx + 0.5f, by, bz + 1.5f);   // in front of it, not inside
    s_mustLeavePortal = false;
}

#ifdef AUTOSTART_WORLD
// Test builds only: look around (a quarter turn every 5 s) and, after 30 s in
// the Nether, step into the nearest portal once to test the trip back.
void dimensionAutotest() {
    static int ticks = 0;
    static bool returned = false;
    LocalPlayer* p = g_level.player;
    if (!p || g_dimSwitch.pending) return;
    ++ticks;
    if (g_dimension == DIM_NETHER && ticks % 100 == 0) { p->yRot += 90.0f; p->xRot = 10.0f; }
    if (g_dimension != DIM_NETHER || returned || ticks < 600) return;
    const int px = (int)floorf(p->x), pz = (int)floorf(p->z);
    for (int dz = -8; dz <= 8; dz++)
        for (int dx = -8; dx <= 8; dx++)
            for (int y = 1; y < WORLD_H - 1; y++)
                if (worldBlock(&g_world, px + dx, y, pz + dz) == BLOCK_PORTAL &&
                    worldBlock(&g_world, px + dx, y - 1, pz + dz) != BLOCK_PORTAL) {
                    returned = true;
                    s_mustLeavePortal = false;
                    placePlayer(px + dx + 0.5f, y, pz + dz + 0.5f);
                    return;
                }
}
#endif
