#ifndef MCPSP_WORLD_LEVEL_DIMENSION_H
#define MCPSP_WORLD_LEVEL_DIMENSION_H

#include <stddef.h>

// The world the player is in. The Overworld keeps its chunks in the save folder
// itself, the other dimensions in a sub folder of it (DIM-1 / DIM1, as in Java
// Edition), so an existing save opens unchanged.
enum { DIM_OVERWORLD = 0, DIM_NETHER = -1, DIM_END = 1 };

extern int g_dimension;

static inline bool dimIsNether() { return g_dimension == DIM_NETHER; }
static inline bool dimIsEnd()    { return g_dimension == DIM_END; }

// Folder holding this dimension's chunks and entities (created on demand).
void dimensionDir(const char* saveDir, int dim, char* out, size_t n);

// A pending trip to another dimension. The game saves the world, reloads it
// in the target dimension and then places the player (portalArrive).
struct DimensionSwitch {
    bool  pending;
    int   target;
    float x, y, z;       // where the player arrives (target dimension coords)
    bool  viaPortal;     // find or build a Nether portal there
    bool  endExit;       // leaving the End: go to the spawn point
};
extern DimensionSwitch g_dimSwitch;

// Ask for a trip; picked up by the game loop (render.cpp).
void dimensionRequest(int target, float x, float y, float z, bool viaPortal);

// Player standing in a portal: counts time and triggers the trip.
void dimensionPortalTick();

// After the target dimension has loaded: find or build the arrival portal and
// put the player there.
void dimensionArrive();

// Ambient light floor and sky for the active dimension.
float dimensionAmbient();

#endif
