// Pressure plates. A pressed plate primes the TNT up to two blocks under it
// (the desert pyramid's trap: plate, a sandstone layer, nine TNT) and opens
// the doors around it; when it is let go the doors close again.
#include "world/level/tile/pressure_plate.h"
#include "world/level/world.h"
#include "world/level/level.h"
#include "world/level/chunk/chunk.h"

extern Level g_level;

namespace {
struct Held { int x, y, z, last; bool used; };
const int N = 16;
Held s_held[N];
int s_now = 0;

void click(int x, int y, int z, float pitch) {
    g_level.playSound(x + 0.5f, y + 0.1f, z + 0.5f, "random.click", 0.3f, pitch);
}

// doors in the 3x3 around the plate (their lower half at the plate's level)
void doors(World* w, int x, int y, int z, bool open) {
    for (int dx = -1; dx <= 1; dx++)
        for (int dz = -1; dz <= 1; dz++) {
            if (!dx && !dz) continue;
            const int ax = x + dx, az = z + dz;
            const unsigned char id = worldBlock(w, ax, y, az);
            if (id != BLOCK_DOOR_WOOD && id != BLOCK_DOOR_IRON) continue;
            const unsigned char d = worldData(w, ax, y, az);
            if (d & 8) continue;                       // upper half
            const bool isOpen = (d & 4) != 0;
            if (isOpen == open) continue;
            worldSetBlockAndData(w, ax, y, az, id, open ? (d | 4) : (d & ~4));
            worldRebuildAroundNow(w, ax, y, az);
            g_level.playSound(ax + 0.5f, y + 0.5f, az + 0.5f, open ? "random.door_open" : "random.door_close",
                              1.0f, 0.9f);
        }
}
}

void pressurePlateStep(World* w, int x, int y, int z) {
    int freeSlot = -1;
    for (int i = 0; i < N; i++) {
        if (s_held[i].used && s_held[i].x == x && s_held[i].y == y && s_held[i].z == z) {
            s_held[i].last = s_now;
            return;
        }
        if (!s_held[i].used && freeSlot < 0) freeSlot = i;
    }
    if (freeSlot < 0) return;
    Held& h = s_held[freeSlot];
    h.x = x; h.y = y; h.z = z; h.last = s_now; h.used = true;
    const unsigned char id = worldBlock(w, x, y, z);
    worldSetBlockAndData(w, x, y, z, id, worldData(w, x, y, z) | 1);
    worldRebuildAroundNow(w, x, y, z);
    click(x, y, z, 0.6f);
    for (int dy = -2; dy <= -1; dy++)
        for (int dx = -1; dx <= 1; dx++)
            for (int dz = -1; dz <= 1; dz++)
                if (worldBlock(w, x + dx, y + dy, z + dz) == BLOCK_TNT)
                    worldPrimeTnt(w, x + dx, y + dy, z + dz, 80, true);
    doors(w, x, y, z, true);
}

void pressurePlateTick(World* w) {
    s_now++;
    for (int i = 0; i < N; i++) {
        Held& h = s_held[i];
        if (!h.used || s_now - h.last <= 10) continue;
        h.used = false;
        const unsigned char id = worldBlock(w, h.x, h.y, h.z);
        if (isPlate(id)) {
            worldSetBlockAndData(w, h.x, h.y, h.z, id, worldData(w, h.x, h.y, h.z) & ~1);
            worldRebuildAroundNow(w, h.x, h.y, h.z);
            click(h.x, h.y, h.z, 0.5f);
        }
        doors(w, h.x, h.y, h.z, false);
    }
}
