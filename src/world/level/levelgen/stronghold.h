#ifndef MCPSP_WORLD_LEVELGEN_STRONGHOLD_H
#define MCPSP_WORLD_LEVELGEN_STRONGHOLD_H

struct World;

// Three underground portal rooms on a ring around the world origin, placed from
// the world seed. Each holds the 12-frame End portal over a pool of lava.
enum { STRONGHOLD_COUNT = 3, STRONGHOLD_Y = 24, STRONGHOLD_PORTAL_Y = STRONGHOLD_Y + 2 };

void strongholdPos(long seed, int index, int* x, int* z);
// Nearest portal room to (x, z); returns its centre.
void strongholdNearest(long seed, float x, float z, int* sx, int* sz);
// Writes the part of every room that falls in this chunk's populate area.
void strongholdCell(World* w, long seed, int chunkX, int chunkZ);

// Called after an Eye of Ender is put into the frame at (x, y, z): lights the
// portal when the ring around it is complete. Returns true if it opened.
bool endPortalTryActivate(World* w, int x, int y, int z);

// Relights the freshly written stronghold parts, one box per call (game tick).
void strongholdLightTick(World* w);
void strongholdClearQueue();

#endif
